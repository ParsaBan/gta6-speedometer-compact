#include <gtest/gtest.h>

#include <algorithm>
#include <cstring>
#include <deque>
#include <map>

#include "game/addresses.h"
#include "game/ring_hud.h"

namespace {

using Buf = std::vector<std::uint8_t>;
std::uintptr_t at(const Buf& b) { return reinterpret_cast<std::uintptr_t>(b.data()); }
template <class T>
void put(std::uintptr_t w, std::size_t off, T v) { std::memcpy(reinterpret_cast<void*>(w + off), &v, sizeof v); }
template <class T>
T get(std::uintptr_t w, std::size_t off) { T v; std::memcpy(&v, reinterpret_cast<void*>(w + off), sizeof v); return v; }

struct Fake {
  std::deque<Buf> widgets;
  std::deque<std::vector<std::uintptr_t>> lists;
  std::map<std::uintptr_t, std::string> text;
  std::map<std::uintptr_t, int> relaid;
  std::map<std::uintptr_t, int> opacity;
  std::vector<Icon> icons;
  gauge::Look look;
  std::uint32_t paints = 0;
  int heapDepth = 0;
  bool canPaint = true, canInsert = true;
} g;

std::uintptr_t u(void* p) { return reinterpret_cast<std::uintptr_t>(p); }

RingFns fakeFns() {
  return {[]() -> void* { return g.widgets.emplace_back(0x178).data(); },
          []() -> void* { return g.widgets.emplace_back(0x1E8).data(); },
          [](void* panel, void* child, std::uint32_t) -> std::uint8_t {
            EXPECT_EQ(g.heapDepth, 1);
            const auto n = get<std::uint32_t>(u(panel), widget::kChildCount);
            if (!g.canInsert) return 0;
            EXPECT_LT(n, get<std::uint32_t>(u(panel), widget::kChildCapacity));
            put(get<std::uintptr_t>(u(panel), widget::kChildren), n * 8, u(child));
            put(u(panel), widget::kChildCount, n + 1);
            return 1;
          },
          [](void*, std::uint32_t f) { if (f == widget::kDirtyShape && g.canPaint) ++g.paints; },
          [](void* w, std::uint8_t v) { put(u(w), widget::kVisible, v); },
          [](void* w, const char* t) { g.text[u(w)] = t; },
          [](void* w) { ++g.relaid[u(w)]; },
          [](void* saved, std::uint32_t) -> void* { ++g.heapDepth; put(u(saved), 0, std::uintptr_t{77}); return saved; },
          [](std::uintptr_t h) { --g.heapDepth; EXPECT_EQ(h, 77u); },
          [](std::uint64_t, std::uint64_t n) -> void* { return g.lists.emplace_back(n / 8).data(); },
          [](std::uintptr_t) { return true; },
          [](const gauge::Look& l) { g.look = l; },
          [] { return g.paints; },
          [](void* w, std::uint8_t percent) { g.opacity[u(w)] = percent; },
          [](std::uintptr_t, std::array<float, 2>, std::uint64_t) { return std::span<const Icon>(g.icons); }};
}

struct Minimap {
  Buf cm = Buf(0x400), text = Buf(0x1E8), panel = Buf(0x200), frame = Buf(0x200);
  std::vector<std::uintptr_t> children{at(panel)};
  Minimap() {
    put(at(cm), minimap::kAltimeterText, at(text));
    put(at(text), widget::kParent, at(panel));
    put(at(text), widget::kFont, 0xABCDu);
    put(at(text), widget::kPointSize, std::int16_t{30});
    put(at(panel), widget::kParent, at(frame));
    put(at(frame), widget::kChildCount, 1u);
    put(at(frame), widget::kChildCapacity, 1u);
    put(at(frame), widget::kChildren, u(children.data()));
    put(at(frame), widget::kShown, std::uint8_t{1});
    put(at(frame), widget::kSize, std::array{764.0f, 496.0f});
  }
  std::uintptr_t child(int i) const { return get<std::uintptr_t>(get<std::uintptr_t>(at(frame), widget::kChildren), i * 8); }
  std::uint32_t count() const { return get<std::uint32_t>(at(frame), widget::kChildCount); }
};

class Ring : public ::testing::Test {
 protected:
  void SetUp() override { g = {}; }
  bool frame(Minimap& m, std::optional<float> mph, float limit = 0, Margins margins = {}) {
    if (mph) *mph /= 2.2369363f;
    const bool ok = hud.tick(at(m.cm), mph, limit / 2.2369363f, margins, now += 16);
    // The game lays the widgets out: 1.5 units per point, 0.6 wide per letter.
    for (auto& w : g.widgets) {
      if (w.size() == 0x178) { put(at(w), widget::kSize, get<std::array<float, 2>>(at(w), widget::kFixedSize)); continue; }
      const float h = get<std::int16_t>(at(w), widget::kPointSize) * 1.5f;
      put(at(w), widget::kSize, std::array{h * 0.6f * g.text[at(w)].size(), h});
    }
    return ok;
  }
  void run(Minimap& m, int n, float mph, float limit = 0) { for (int i = 0; i < n; ++i) EXPECT_TRUE(frame(m, mph, limit)); }
  std::uint64_t now = 1000;
  std::vector<std::string> log;
  RingHud hud{fakeFns(), true, [this](const std::string& s) { log.push_back(s); }};
};

}  // namespace

TEST_F(Ring, AddsItsWidgetsOnceAndCentresTheText) {
  Minimap m;
  const Buf text0 = m.text, panel0 = m.panel, cm0 = m.cm;
  run(m, 60, 57);
  ASSERT_EQ(m.count(), 4u);
  const auto ring = m.child(1), number = m.child(2), unit = m.child(3);
  EXPECT_EQ(m.child(0), at(m.panel));
  EXPECT_EQ(g.widgets.size(), 3u);
  EXPECT_EQ(g.text[number], "57");
  EXPECT_EQ(g.text[unit], "mph");
  EXPECT_EQ(get<std::uint32_t>(number, widget::kFont), 0xABCDu);
  EXPECT_NEAR(g.look.mph, 57, 0.01);
  for (auto w : {ring, number, unit}) {
    EXPECT_EQ(get<std::uint8_t>(w, widget::kVisible), 1);
    EXPECT_EQ(get<std::uint32_t>(w, widget::kHAlign), kAlignRight);
    EXPECT_EQ(get<std::uint32_t>(w, widget::kVAlign), 2u);
  }
  // Ring centre 126.5 from the frame's edges, in both directions.
  EXPECT_EQ(get<float>(ring, widget::kMargins + 8) + gauge::kRadius, 126.5f);
  EXPECT_EQ(get<float>(ring, widget::kMargins + 12) + gauge::kRadius, 126.5f);
  const auto s = get<std::array<float, 2>>(number, widget::kSize);
  EXPECT_NEAR(get<float>(number, widget::kMargins + 8) + s[0] / 2, 126.5, 0.01);
  EXPECT_NEAR(get<float>(number, widget::kMargins + 12) + s[1] / 2, 126.5 + gauge::kNumberRise, 0.01);
  EXPECT_EQ(get<std::int16_t>(number, widget::kPointSize), gauge::kNumberPoints);
  EXPECT_EQ(get<std::int16_t>(unit, widget::kPointSize), gauge::kUnitPoints);
  // The game's own widgets are untouched.
  EXPECT_EQ(m.text, text0);
  EXPECT_EQ(m.panel, panel0);
  EXPECT_EQ(m.cm, cm0);
  // Nothing is laid out again while nothing changes.
  const auto before = g.relaid;
  const auto paints = g.paints;
  run(m, 60, 57);
  EXPECT_EQ(g.relaid, before);
  EXPECT_EQ(g.paints, paints);
  EXPECT_EQ(g.widgets.size(), 3u);
  EXPECT_EQ(g.heapDepth, 0);
}

TEST_F(Ring, TheOldChildListIsLeftAlone) {
  Minimap m;
  run(m, 1, 10);
  EXPECT_NE(get<std::uintptr_t>(at(m.frame), widget::kChildren), u(m.children.data()));
  EXPECT_EQ(m.children[0], at(m.panel));
}

TEST_F(Ring, HidesOnFootOnTheFullMapAndComesBack) {
  Minimap m;
  EXPECT_TRUE(frame(m, std::nullopt));
  EXPECT_TRUE(g.widgets.empty());  // nothing added before the first drive
  run(m, 5, 30);
  EXPECT_TRUE(frame(m, std::nullopt));
  for (int i = 1; i < 4; ++i) EXPECT_EQ(get<std::uint8_t>(m.child(i), widget::kVisible), 0);
  run(m, 5, 30);
  EXPECT_EQ(get<std::uint8_t>(m.child(1), widget::kVisible), 1);
  put(at(m.cm), minimap::kMode, 2u);
  EXPECT_TRUE(frame(m, 30.0f));
  EXPECT_EQ(get<std::uint8_t>(m.child(1), widget::kVisible), 0);
  EXPECT_EQ(m.count(), 4u);
}

TEST_F(Ring, ThreeDigitsShrink) {
  Minimap m;
  run(m, 60, 99);
  const auto big = get<std::int16_t>(m.child(2), widget::kPointSize);
  run(m, 60, 100);
  EXPECT_EQ(g.text[m.child(2)], "100");
  EXPECT_LT(get<std::int16_t>(m.child(2), widget::kPointSize), big);
}

TEST_F(Ring, LimitSignAppearsNearTheLimit) {
  Minimap m;
  run(m, 60, 39, 45);
  EXPECT_EQ(g.look.signOut, 0);
  run(m, 60, 40.2f, 45);
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_EQ(g.look.limit, 45);
  RingHud plain{fakeFns(), false, {}};
  Minimap other;
  for (int i = 0; i < 60; ++i) plain.tick(at(other.cm), 40.0f, 20.0f, {}, now += 16);
  EXPECT_EQ(g.look.signOut, 0);
}

TEST_F(Ring, TurnsPinkOverTheLimitWithAndWithoutTheSign) {
  Minimap m;
  run(m, 60, 45, 45);
  EXPECT_FALSE(g.look.over);
  run(m, 60, 47, 45);
  EXPECT_TRUE(g.look.over);
  run(m, 60, 44, 45);
  EXPECT_FALSE(g.look.over);
  run(m, 60, 100);  // still the last road's limit for a moment, then none
  EXPECT_TRUE(g.look.over);
  run(m, 200, 100);
  EXPECT_FALSE(g.look.over);
  RingHud plain{fakeFns(), false, {}};
  Minimap other;
  for (int i = 0; i < 60; ++i) plain.tick(at(other.cm), 22.0f, 20.0f, {}, now += 16);
  EXPECT_TRUE(g.look.over);
  EXPECT_EQ(g.look.signOut, 0);
}

TEST_F(Ring, MarginsFromTheIniMoveEverything) {
  Minimap m;
  run(m, 60, 57);
  const float number = get<float>(m.child(2), widget::kMargins + 8);
  frame(m, 57.0f, 0, {193, -1});
  EXPECT_EQ(get<float>(m.child(1), widget::kMargins + 8), 193);
  EXPECT_NEAR(get<float>(m.child(2), widget::kMargins + 8) - number, 99.5, 0.01);
  EXPECT_EQ(get<float>(m.child(1), widget::kMargins + 12), 93.5f);
}

// The ring's centre is at (637.5, 369.5) in a 764 x 496 frame, the sign spans x 541.5 to 598.5.
TEST_F(Ring, OnlyThePartOverAnIconFades) {
  Minimap m;
  run(m, 60, 44, 45);
  EXPECT_EQ(g.look.ringOpacity, 1);
  EXPECT_EQ(g.look.signOpacity, 1);
  EXPECT_EQ(g.opacity[m.child(2)], 100);
  EXPECT_EQ(g.opacity[m.child(3)], 82);

  g.icons = {{684, 384, 21}};  // the ring's right side
  run(m, 60, 44, 45);
  EXPECT_FLOAT_EQ(g.look.ringOpacity, 0.35f);
  EXPECT_EQ(g.look.signOpacity, 1);
  EXPECT_EQ(g.opacity[m.child(2)], 35);
  EXPECT_EQ(g.opacity[m.child(3)], 28);

  g.icons = {{530, 370, 21}};  // the sign's left side
  run(m, 60, 44, 45);
  EXPECT_EQ(g.look.ringOpacity, 1);
  EXPECT_FLOAT_EQ(g.look.signOpacity, 0.35f);
  EXPECT_EQ(g.opacity[m.child(2)], 100);

  g.icons = {{300, 200, 21}};
  run(m, 60, 44, 45);
  EXPECT_EQ(g.look.signOpacity, 1);
}

TEST_F(Ring, IconFadingCanBeSwitchedOff) {
  Minimap m;
  hud.setIconOpacity(1);
  g.icons = {{637, 370, 21}};
  run(m, 60, 30);
  EXPECT_EQ(g.look.ringOpacity, 1);
  EXPECT_EQ(g.opacity[m.child(2)], 100);
}

TEST_F(Ring, GivesUpWhenItNeverGetsPainted) {
  Minimap m;
  g.canPaint = false;
  int ticks = 0;
  while (frame(m, 30.0f) && ticks < 1000) ++ticks;
  EXPECT_NEAR(ticks * 16, 2000, 60);
  EXPECT_EQ(get<std::uint8_t>(m.child(1), widget::kVisible), 0);
  EXPECT_FALSE(frame(m, 30.0f));
}

TEST_F(Ring, AHiddenMinimapIsNotAFailure) {
  Minimap m;
  g.canPaint = false;
  put(at(m.frame), widget::kShown, std::uint8_t{0});
  run(m, 500, 30);
}

TEST_F(Ring, RepaintsWhenTheMinimapComesBack) {
  Minimap m;
  run(m, 60, 30);
  put(m.child(1), widget::kShown, std::uint8_t{1});
  run(m, 5, 30);
  put(m.child(1), widget::kShown, std::uint8_t{0});
  run(m, 5, 30);
  const auto before = g.paints;
  put(m.child(1), widget::kShown, std::uint8_t{1});
  run(m, 5, 30);
  EXPECT_EQ(g.paints, before + 1);
}

TEST_F(Ring, FallsBackWhenItCannotBeAdded) {
  Minimap m;
  g.canInsert = false;
  EXPECT_FALSE(frame(m, 30.0f));
  EXPECT_FALSE(frame(m, 30.0f));
  EXPECT_EQ(g.heapDepth, 0);
  Minimap bare;
  put(at(bare.cm), minimap::kAltimeterText, std::uintptr_t{0});
  EXPECT_FALSE(frame(bare, 30.0f));
}

TEST_F(Ring, ANewFrameGetsNewWidgets) {
  Minimap m, other;
  run(m, 5, 30);
  const Buf old = g.widgets[0];
  put(at(m.panel), widget::kParent, at(other.frame));
  run(m, 5, 60);
  EXPECT_EQ(other.count(), 4u);
  EXPECT_EQ(m.count(), 4u);
}

TEST_F(Ring, EachPartCanBeSwitchedOffWhileDriving) {
  Minimap m;
  const auto visible = [&](int i) { return get<std::uint8_t>(m.child(i), widget::kVisible) == 1; };
  run(m, 60, 47, 45);
  hud.setShown({true, false});
  run(m, 5, 47, 45);
  EXPECT_EQ(g.look.signOut, 0);
  EXPECT_TRUE(g.look.ring);
  EXPECT_TRUE(g.look.over);  // still pink
  EXPECT_TRUE(visible(1) && visible(2) && visible(3));

  hud.setShown({false, true});
  run(m, 60, 47, 45);
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_FALSE(g.look.ring);
  EXPECT_TRUE(visible(1));
  EXPECT_FALSE(visible(2) || visible(3));
  g.icons = {{530, 370, 21}};  // where the sign was
  run(m, 60, 47, 45);
  EXPECT_EQ(g.look.signOpacity, 1);
  g.icons = {{637, 370, 21}};  // where it is now
  run(m, 60, 47, 45);
  EXPECT_FLOAT_EQ(g.look.signOpacity, 0.35f);

  hud.setShown({false, false});
  run(m, 5, 47, 45);
  EXPECT_FALSE(visible(1) || visible(2) || visible(3));
  hud.setShown({true, true});
  run(m, 60, 47, 45);
  EXPECT_TRUE(visible(1) && visible(2) && visible(3));
  EXPECT_TRUE(g.look.ring);
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_EQ(m.count(), 4u);
}

TEST_F(Ring, StartsWithOnlyTheSignOrNothing) {
  Minimap m, other;
  hud.setShown({false, false});
  run(m, 60, 47, 45);
  EXPECT_TRUE(g.widgets.empty());
  hud.setShown({false, true});
  run(other, 300, 47, 45);  // hidden text is not taken for a failure
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_EQ(get<std::uint8_t>(other.child(1), widget::kVisible), 1);
  EXPECT_EQ(get<std::uint8_t>(other.child(2), widget::kVisible), 0);
}

TEST_F(Ring, KmhChangesTheNumbersNotTheBar) {
  Minimap m;
  run(m, 60, 67, 70);
  EXPECT_EQ(g.text[m.child(2)], "67");
  EXPECT_EQ(g.look.limit, 70);
  hud.setUnits(Units::kmh);
  run(m, 60, 67, 70);
  EXPECT_EQ(g.text[m.child(2)], "108");
  EXPECT_EQ(g.text[m.child(3)], "km/h");
  EXPECT_EQ(get<std::int16_t>(m.child(2), widget::kPointSize), gauge::kWideNumberPoints);
  EXPECT_EQ(g.look.limit, 113);
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_FALSE(g.look.over);
  EXPECT_NEAR(g.look.mph, 67, 0.01);
  EXPECT_NE(std::find(log.begin(), log.end(), "road limit 113 km/h"), log.end());
  run(m, 60, 71, 70);
  EXPECT_TRUE(g.look.over);
  hud.setUnits(Units::mph);
  run(m, 60, 67, 70);
  EXPECT_EQ(g.text[m.child(2)], "67");
  EXPECT_EQ(g.text[m.child(3)], "mph");
  EXPECT_EQ(g.look.limit, 70);
}

TEST_F(Ring, RoundedLimitsMoveTheSignAndThePinkBarTogether) {
  Minimap m;
  hud.setUnits(Units::kmh);
  run(m, 60, 112 / 1.609344f, 70);
  EXPECT_EQ(g.look.limit, 113);
  EXPECT_FALSE(g.look.over);
  hud.setUnits(Units::kmh, true);
  run(m, 60, 112 / 1.609344f, 70);
  EXPECT_EQ(g.look.limit, 110);
  EXPECT_TRUE(g.look.over);
  run(m, 60, 110 / 1.609344f, 70);
  EXPECT_FALSE(g.look.over);
  hud.setUnits(Units::mph, true);
  run(m, 60, 70, 70);
  EXPECT_EQ(g.look.limit, 70);
}

TEST_F(Ring, SizeChangesWhileDriving) {
  Minimap m;
  run(m, 60, 57, 70);
  hud.setTuning({.size = 1.5f});
  run(m, 60, 57, 70);
  const auto ring = m.child(1), number = m.child(2), unit = m.child(3);
  EXPECT_EQ(get<float>(ring, widget::kFixedSize), gauge::kWidth * 1.5f);
  EXPECT_EQ(get<float>(ring, widget::kFixedSize + 4), gauge::kHeight * 1.5f);
  EXPECT_EQ(get<float>(ring, widget::kMargins + 8), 93.5f);  // the corner stays put
  EXPECT_EQ(g.look.size, 1.5f);
  EXPECT_EQ(get<std::int16_t>(number, widget::kPointSize), 39);
  EXPECT_EQ(get<std::int16_t>(unit, widget::kPointSize), 20);
  const auto s = get<std::array<float, 2>>(number, widget::kSize);
  EXPECT_NEAR(get<float>(number, widget::kMargins + 8) + s[0] / 2, 93.5 + 1.5 * gauge::kRadius, 0.01);
  const auto relaid = g.relaid;
  run(m, 60, 57, 70);
  EXPECT_EQ(g.relaid, relaid);
  // Its bigger self covers an icon the normal one does not reach.
  g.icons = {{764 - 93.5f - 49.5f, 496 - 93.5f - 90, 5}};
  run(m, 60, 57, 70);
  EXPECT_FLOAT_EQ(g.look.ringOpacity, 0.35f);
  hud.setTuning({});
  run(m, 60, 57, 70);
  EXPECT_EQ(g.look.ringOpacity, 1);
  EXPECT_EQ(get<float>(ring, widget::kFixedSize), gauge::kWidth);
  EXPECT_EQ(get<std::int16_t>(number, widget::kPointSize), gauge::kNumberPoints);
}

TEST_F(Ring, AlwaysOnSignLeewayAndColours) {
  Minimap m;
  hud.setTuning({.alwaysLimit = true, .leeway = 5, .ring = 0xFF112233, .over = 0xFF445566});
  run(m, 60, 20, 45);
  EXPECT_EQ(g.look.signOut, 1);
  EXPECT_EQ(g.look.ringArgb, 0xFF112233u);
  EXPECT_EQ(g.look.overArgb, 0xFF445566u);
  run(m, 60, 50, 45);
  EXPECT_FALSE(g.look.over);
  run(m, 60, 51, 45);
  EXPECT_TRUE(g.look.over);
}

#include <gtest/gtest.h>

#include <cstring>
#include <map>
#include <string>
#include <vector>

#include "game/addresses.h"
#include "game/minimap_driver.h"

namespace {

using Buf = std::vector<std::uint8_t>;
std::uintptr_t at(const Buf& b) { return reinterpret_cast<std::uintptr_t>(b.data()); }
template <class T>
void put(Buf& b, std::size_t off, T v) { std::memcpy(b.data() + off, &v, sizeof v); }
template <class T>
T get(const Buf& b, std::size_t off) { T v; std::memcpy(&v, b.data() + off, sizeof v); return v; }

std::vector<std::string> gTexts;
std::map<void*, int> gInvalidated;
int gHorizonHidden = -1;

GameFns fakeFns() {
  return {[](void*, const char* t) { gTexts.push_back(t); },
          [](void* w, std::uint8_t v) { static_cast<std::uint8_t*>(w)[widget::kVisible] = v; },
          [](void*, std::uint8_t h) { gHorizonHidden = h; },
          [](void* f, std::uint8_t s, std::uint32_t) { *static_cast<std::uint8_t*>(f) = s; },
          [](void* w) { ++gInvalidated[w]; }};
}

struct Minimap {
  Buf cm = Buf(0x400), vp = Buf(0x40), text = Buf(0x200), panel = Buf(0x200),
      arrow = Buf(0x200);
  std::uintptr_t children[2] = {at(arrow), at(text)};

  explicit Minimap(bool marginsOnPanel = true) {
    put(cm, minimap::kViewport, at(vp));
    put(cm, minimap::kAltimeterText, at(text));
    put(text, widget::kParent, at(panel));
    put(panel, widget::kChildCount, std::uint32_t{2});
    put(panel, widget::kChildren, reinterpret_cast<std::uintptr_t>(children));
    put(arrow, widget::kNameHash, widget::kHashPanArrow);
    put(arrow, widget::kVisible, std::uint8_t{1});
    put(arrow, widget::kFlag153, std::uint8_t{1});
    Buf& m = marginsOnPanel ? panel : text;
    put(m, widget::kMargins, 96.0f);
    put(m, widget::kMargins + 12, 96.0f);
  }
  float left(const Buf& w) const { return get<float>(w, widget::kMargins); }
  float right(const Buf& w) const { return get<float>(w, widget::kMargins + 8); }
  std::uint32_t align(const Buf& w) const { return get<std::uint32_t>(w, widget::kHAlign); }
  std::uint8_t flag(std::uint32_t off) const { return cm[off]; }
};

class Driver : public ::testing::Test {
 protected:
  void SetUp() override {
    gTexts.clear();
    gInvalidated.clear();
    gHorizonHidden = -1;
  }
  // One frame as the game runs it. Returns true if the game's own altimeter code ran.
  bool frame(Minimap& m, std::optional<float> mps, Margins margins = {}) {
    now += 100;
    const std::uintptr_t cm = at(m.cm);
    d.beginTick(cm, mps, margins, now);
    bool gameRan = false;
    if (m.flag(minimap::kAltimeterEnabled) == 1) gameRan = !d.updateAltimeter(cm);
    d.endTick(cm);
    return gameRan;
  }
  std::uint64_t now = 1000;
  std::vector<std::string> log;
  MinimapDriver d{fakeFns(), [this](const std::string& s) { log.push_back(s); }};
};

}  // namespace

TEST_F(Driver, ShowsSpeedAtBottomRightAndPutsEverythingBack) {
  for (const bool onPanel : {true, false}) {
    SetUp();
    Minimap m(onPanel);
    const Buf text0 = m.text, panel0 = m.panel, arrow0 = m.arrow;
    const Buf& carrier = onPanel ? m.panel : m.text;

    EXPECT_FALSE(frame(m, 26.8224f));
    EXPECT_EQ(gTexts, std::vector<std::string>{"60 mph"});
    EXPECT_EQ(m.align(m.text), kAlignRight);
    EXPECT_EQ(m.align(m.panel), kAlignRight);
    EXPECT_EQ(m.left(carrier), 0.0f);
    EXPECT_EQ(m.right(carrier), 96.0f);
    EXPECT_EQ(m.flag(minimap::kShowAltimeter), 1);
    EXPECT_EQ(m.flag(minimap::kAltimeterEnabled), 0);  // raised for the tick only
    EXPECT_EQ(m.arrow[widget::kVisible], 0);
    EXPECT_EQ(gHorizonHidden, 1);

    EXPECT_FALSE(frame(m, std::nullopt));
    EXPECT_EQ(m.text, text0);
    EXPECT_EQ(m.panel, panel0);
    EXPECT_EQ(m.arrow, arrow0);
    EXPECT_EQ(m.flag(minimap::kShowAltimeter), 0);
    EXPECT_EQ(m.flag(minimap::kAltimeterEnabled), 0);
    EXPECT_EQ(m.flag(minimap::kAltimeterDirty), 1);  // the game rewrites its own text next
  }
}

TEST_F(Driver, UntouchedWhenNeverInAVehicle) {
  Minimap m;
  const Buf cm0 = m.cm, panel0 = m.panel;
  frame(m, std::nullopt);
  EXPECT_EQ(m.cm, cm0);
  EXPECT_EQ(m.panel, panel0);
  EXPECT_TRUE(gTexts.empty());
}

TEST_F(Driver, GameAltimeterRunsInAircraft) {
  Minimap m;
  put(m.cm, minimap::kAltimeterEnabled, std::uint8_t{1});
  EXPECT_TRUE(frame(m, std::nullopt));
  EXPECT_FALSE(frame(m, 10.0f));      // car
  EXPECT_TRUE(frame(m, std::nullopt));  // back into a plane: same frame hands over
  EXPECT_EQ(m.align(m.text), kAlignLeft);
  EXPECT_EQ(m.flag(minimap::kAltimeterEnabled), 1);
}

TEST_F(Driver, LayoutIsOnlyRedoneWhenItChanges) {
  Minimap m;
  for (int i = 0; i < 10; ++i) frame(m, 10.0f);
  EXPECT_EQ(gInvalidated[m.panel.data()], 1);
  EXPECT_EQ(gTexts.size(), 1u);
  // New margins from the ini, then back to the originals on release.
  frame(m, 10.0f, {40, 20});
  EXPECT_EQ(m.right(m.panel), 40.0f);
  EXPECT_EQ(gInvalidated[m.panel.data()], 2);
  frame(m, std::nullopt);
  EXPECT_EQ(m.left(m.panel), 96.0f);
  EXPECT_EQ(m.right(m.panel), 0.0f);
}

TEST_F(Driver, ReappliesWhenTheGameResetsTheLayout) {
  Minimap m;
  frame(m, 10.0f);
  put(m.panel, widget::kHAlign, kAlignLeft);
  put(m.panel, widget::kMargins, 50.0f);
  put(m.panel, widget::kMargins + 8, 0.0f);
  frame(m, 10.0f);
  EXPECT_EQ(m.right(m.panel), 50.0f);
  frame(m, std::nullopt);
  EXPECT_EQ(m.left(m.panel), 50.0f);
}

TEST_F(Driver, NewWidgetsAreBoundAndOldOnesLeftAlone) {
  Minimap m, other;
  frame(m, 10.0f);
  const Buf oldText = m.text;
  put(m.cm, minimap::kAltimeterText, at(other.text));
  frame(m, 10.0f);
  EXPECT_EQ(other.align(other.text), kAlignRight);
  frame(m, std::nullopt);
  EXPECT_EQ(other.align(other.text), kAlignLeft);
  EXPECT_EQ(m.text, oldText);
}

TEST_F(Driver, HiddenOnTheFullMapAndWithoutAWidget) {
  Minimap m;
  put(m.cm, minimap::kMode, std::uint32_t{2});
  frame(m, 10.0f);
  EXPECT_TRUE(gTexts.empty());
  Minimap bare;
  put(bare.cm, minimap::kAltimeterText, std::uintptr_t{0});
  frame(bare, 10.0f);
  EXPECT_TRUE(gTexts.empty());
  EXPECT_EQ(bare.flag(minimap::kShowAltimeter), 0);
  EXPECT_EQ(bare.flag(minimap::kAltimeterEnabled), 0);
}

TEST_F(Driver, TextUpdatesAreThrottledAndSettledLayoutIsLogged) {
  Minimap m;
  frame(m, 10.0f);
  const std::uintptr_t cm = at(m.cm);
  d.beginTick(cm, 20.0f, {}, now + 10);  // 10 ms later: too soon
  d.updateAltimeter(cm);
  d.endTick(cm);
  EXPECT_EQ(gTexts.size(), 1u);
  frame(m, 20.0f);
  EXPECT_EQ(gTexts.back(), "45 mph");
  for (int i = 0; i < 100; ++i) frame(m, 20.0f);
  int settled = 0;
  for (const auto& l : log) settled += l.starts_with("speed layout: panel");
  EXPECT_EQ(settled, 1);
}

TEST_F(Driver, ChangingTheUnitsRewritesTheText) {
  Minimap m;
  frame(m, 26.8224f);
  d.setUnits(Units::kmh);
  frame(m, 26.8224f);
  EXPECT_EQ(gTexts, (std::vector<std::string>{"60 mph", "97 km/h"}));
  frame(m, std::nullopt);
  EXPECT_TRUE(log.back().ends_with("top speed shown 97 km/h")) << log.back();
}

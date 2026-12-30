#include <gtest/gtest.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>

#include "core/gauge.h"
#include "drawing_reader.h"

namespace {

// Everything painted, strokes included, stays inside the widget's box.
void expectInside(const Drawing& d) {
  for (const auto& p : readDrawing(d)) {
    const float pad = p.stroke ? d.strokes[p.stroke - 1].width / 40 : 0;
    for (const auto& c : p.commands) {
      const int k = c.op == 'Q' ? 2 : 0;
      EXPECT_GE(c.v[k] - pad, -0.01f);
      EXPECT_LE(c.v[k] + pad, gauge::kWidth + 0.01f);
      EXPECT_GE(c.v[k + 1] - pad, -0.01f);
      EXPECT_LE(c.v[k + 1] + pad, gauge::kHeight + 0.01f);
    }
  }
}

std::string svg(const Drawing& d) {
  std::string s;
  char b[200];
  for (const auto& p : readDrawing(d)) {
    const std::uint32_t f = p.fill ? d.fills[p.fill - 1] : 0;
    const std::uint32_t k = p.stroke ? d.strokes[p.stroke - 1].argb : 0;
    std::snprintf(b, sizeof b, "<path fill='#%06x' fill-opacity='%.3f' stroke='#%06x' "
                  "stroke-opacity='%.3f' stroke-width='%.2f' d='", f & 0xFFFFFF,
                  (f >> 24) / 255.0, k & 0xFFFFFF, (k >> 24) / 255.0,
                  p.stroke ? d.strokes[p.stroke - 1].width / 20 : 0);
    s += b;
    for (const auto& c : p.commands) {
      if (c.op == 'Q')
        std::snprintf(b, sizeof b, "Q%.2f %.2f %.2f %.2f", c.v[0], c.v[1], c.v[2], c.v[3]);
      else
        std::snprintf(b, sizeof b, "%c%.2f %.2f", c.op, c.v[0], c.v[1]);
      s += b;
    }
    s += "'/>\n";
  }
  return s;
}

}  // namespace

TEST(Gauge, SignIsOnlyPaintedWhenOut) {
  const auto hidden = gauge::draw({.mph = 40, .limit = 45, .signOut = 0});
  EXPECT_EQ(hidden, gauge::draw({.mph = 40}));
  EXPECT_EQ(hidden.fills.size(), 1u);  // the disc alone
  EXPECT_EQ(gauge::draw({.mph = 40, .limit = 45, .signOut = 1}).fills.size(), 2u);
}

TEST(Gauge, RingFillsWithSpeedAndTurnsPinkOverTheLimit) {
  EXPECT_EQ(gauge::draw({.mph = 0}).strokes.size(), 1u);  // empty track
  EXPECT_EQ(gauge::draw({.mph = 110}).strokes.back().argb, 0xFF23E6CF);
  EXPECT_EQ(gauge::draw({.mph = 31, .over = true}).strokes.back().argb, 0xFFFF5F98);
  EXPECT_EQ(gauge::draw({.mph = 120}), gauge::draw({.mph = 250}));
}

TEST(Gauge, SignLetteringClearsTheRingAndThePlatesEdge) {
  for (int limit = 5; limit <= 200; ++limit) {
    const auto d = gauge::draw({30, limit, 1});
    for (const auto& p : readDrawing(d)) {
      if (p.fill || p.stroke < 2 || p.stroke > 3) continue;  // the two lettering layers
      const float pad = d.strokes[p.stroke - 1].width / 40;
      for (const auto& c : p.commands) {
        const int k = c.op == 'Q' ? 2 : 0;
        EXPECT_GT(std::hypot(c.v[k] - gauge::kCentreX, c.v[k + 1] - gauge::kCentreY) - pad, gauge::kRadius) << limit;
        EXPECT_GT(c.v[k] - pad, 3) << limit;  // the plate's outline
        EXPECT_LT(c.v[k] + pad, gauge::kSignWidth - 3) << limit;
      }
    }
  }
}

TEST(Gauge, TheSignNeverTouchesTheRing) {
  for (float out : {0.3f, 1.0f}) {
    const auto d = gauge::draw({30, 45, out});
    const auto paths = readDrawing(d);
    ASSERT_FALSE(paths.empty());
    const float pad = d.strokes[paths[0].stroke - 1].width / 40;  // the plate is painted first
    for (const auto& c : paths[0].commands)
      EXPECT_LE(c.v[c.op == 'Q' ? 2 : 0] + pad, gauge::kSignWidth + 0.01f);
  }
  EXPECT_GT(gauge::kCentreX - gauge::kRadius, gauge::kSignWidth);
}

TEST(Gauge, RingAndSignFadeSeparately) {
  const auto alpha = [](std::uint32_t argb) { return argb >> 24; };
  const auto solid = gauge::draw({30, 45, 1}), ring = gauge::draw({30, 45, 1, false, 0.5f, 1}),
             sign = gauge::draw({30, 45, 1, false, 1, 0.5f});
  ASSERT_EQ(solid.fills.size(), 2u);  // the plate, then the disc
  EXPECT_EQ(ring.fills[0], solid.fills[0]);
  EXPECT_NEAR(alpha(ring.fills[1]), alpha(solid.fills[1]) / 2.0, 1);
  EXPECT_NEAR(alpha(sign.fills[0]), alpha(solid.fills[0]) / 2.0, 1);
  EXPECT_EQ(sign.fills[1], solid.fills[1]);
  EXPECT_TRUE(gauge::looksDifferent({30, 45, 1}, {30, 45, 1, false, 0.5f, 1}));
  EXPECT_TRUE(gauge::looksDifferent({30, 45, 1}, {30, 45, 1, false, 1, 0.5f}));
  EXPECT_FALSE(gauge::looksDifferent({30, 0, 0}, {30, 0, 0, false, 1, 0.5f}));  // no sign to fade
}

TEST(Gauge, StaysInsideItsBox) {
  for (float mph : {0.0f, 33.0f, 120.0f})
    for (int limit : {25, 100})
      for (float out : {0.0f, 0.5f, 1.0f}) expectInside(gauge::draw({mph, limit, out}));
}

TEST(Gauge, RepaintsOnlyForVisibleChanges) {
  EXPECT_FALSE(gauge::looksDifferent({30, 0, 0}, {30.1f, 0, 0}));
  EXPECT_TRUE(gauge::looksDifferent({30, 0, 0}, {30.4f, 0, 0}));
  EXPECT_TRUE(gauge::looksDifferent({30, 0, 0, false}, {30, 0, 0, true}));
  EXPECT_FALSE(gauge::looksDifferent({130, 0, 0}, {180, 0, 0}));
  EXPECT_FALSE(gauge::looksDifferent({30, 35, 0}, {30, 45, 0}));
  EXPECT_TRUE(gauge::looksDifferent({30, 35, 1}, {30, 45, 1}));
}

// For looking at: set SPEEDOMETER_PREVIEW to a file name to get a page of samples.
TEST(Gauge, Preview) {
  char* out = nullptr;
  std::size_t n = 0;
  if (_dupenv_s(&out, &n, "SPEEDOMETER_PREVIEW") != 0 || !out) GTEST_SKIP();
  std::ofstream f(out);
  std::free(out);
  f << "<body style='background:#5d7f6a;margin:12px'><style>svg{width:441px;margin:6px;"
       "stroke-linecap:round;stroke-linejoin:round}text{font-family:Arial;font-weight:700;"
       "font-weight:400;fill:#f9f9f9;text-anchor:middle;dominant-baseline:central}</style>";
  const gauge::Look looks[]{{0, 0, 0},     {57, 0, 0},      {104, 0, 0},   {31, 35, 0.35f},
                            {33, 35, 0.7f}, {41, 45, 1},     {88, 70, 1, true}, {108, 100, 1, true},
                            {62, 65, 1},    {29, 30, 1},     {18, 20, 1},   {47, 0, 0, true}, {67, 113, 1}, {90, 129, 1, true}};
  for (const auto& l : looks)
    f << "<svg viewBox='0 0 " << gauge::kWidth << ' ' << gauge::kHeight << "'>"
      << svg(gauge::draw(l)) << "<text x='96' y='" << gauge::kCentreY - gauge::kNumberRise
      << "' font-size='" << (l.mph * (l.limit > 100 ? 1.609344f : 1) > 99 ? gauge::kWideNumberPoints : gauge::kNumberPoints) << "'>"
      << std::lround(l.mph * (l.limit > 100 ? 1.609344f : 1)) << "</text><text x='96' y='" << gauge::kCentreY + gauge::kUnitDrop
      << "' font-size='" << gauge::kUnitPoints << "' opacity='.82'>" << (l.limit > 100 ? "km/h" : "mph") << "</text></svg>";
}

TEST(Gauge, TheSignAloneTakesTheRingsPlace) {
  const gauge::Look alone{.mph = 44, .limit = 45, .signOut = 1, .ring = false};
  const auto d = gauge::draw(alone);
  EXPECT_EQ(d.fills.size(), 1u);  // the plate, no disc
  expectInside(d);
  const auto paths = readDrawing(d);
  float right = 0;
  for (const auto& c : paths[0].commands) right = std::max(right, c.v[c.op == 'Q' ? 2 : 0]);
  EXPECT_NEAR(right + d.strokes[0].width / 40, gauge::kWidth, 0.1);
  // With no sign either there is still a drawing to replace the last one, but nothing to see.
  const auto none = gauge::draw({.mph = 20, .ring = false});
  ASSERT_FALSE(none.bytes.empty());
  for (auto argb : none.fills) EXPECT_EQ(argb >> 24, 0u);
  EXPECT_TRUE(none.strokes.empty());
  // The speed no longer matters, switching does.
  EXPECT_FALSE(gauge::looksDifferent({.mph = 20, .ring = false}, {.mph = 80, .over = true, .ring = false}));
  EXPECT_TRUE(gauge::looksDifferent({.mph = 20}, {.mph = 20, .ring = false}));
}

TEST(Gauge, SizeScalesEverythingAndColoursAreYours) {
  const gauge::Look look{.mph = 80, .limit = 70, .signOut = 1, .over = true};
  const auto normal = gauge::draw(look);
  for (float size : {0.5f, 1.5f, 2.0f}) {
    gauge::Look other = look;
    other.size = size;
    const auto d = gauge::draw(other);
    const auto a = readDrawing(normal), b = readDrawing(d);
    ASSERT_EQ(a.size(), b.size());
    for (std::size_t i = 0; i < a.size(); ++i) {
      ASSERT_EQ(a[i].commands.size(), b[i].commands.size());
      for (std::size_t j = 0; j < a[i].commands.size(); ++j)
        for (int k = 0; k < (a[i].commands[j].op == 'Q' ? 4 : 2); ++k)
          EXPECT_NEAR(a[i].commands[j].v[k] * size, b[i].commands[j].v[k], 0.01);
    }
    for (std::size_t i = 0; i < d.strokes.size(); ++i)
      EXPECT_NEAR(normal.strokes[i].width * size, d.strokes[i].width, 0.01);
    EXPECT_TRUE(gauge::looksDifferent(look, other));
  }
  gauge::Look mine = look;
  mine.ringArgb = 0xFF112233, mine.overArgb = 0xFF445566;
  EXPECT_EQ(gauge::draw(mine).strokes.back().argb, 0xFF445566);
  EXPECT_TRUE(gauge::looksDifferent(look, mine));
  mine.over = false;
  EXPECT_EQ(gauge::draw(mine).strokes.back().argb, 0xFF112233);
}

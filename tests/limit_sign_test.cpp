#include <gtest/gtest.h>

#include <cmath>
#include <limits>

#include "core/limit_sign.h"

namespace {
struct Drive {
  LimitSign s;
  std::uint64_t t = 1000;
  Units units = Units::mph;
  void go(int ms, int mph, std::optional<int> limit) {
    for (int i = 0; i < ms; i += 10) s.update(t += 10, mph, limit, units);
  }
};
}  // namespace

TEST(LimitSign, PostedSpeedsComeFromTheRoadsMetresPerSecond) {
  EXPECT_EQ(postedLimitFromMps(15.65f, Units::mph), 35);
  EXPECT_EQ(postedLimitFromMps(29.06f, Units::mph), 65);
  EXPECT_EQ(postedLimitFromMps(11.0f, Units::mph), 25);
  EXPECT_FALSE(postedLimitFromMps(0, Units::mph));
  EXPECT_FALSE(postedLimitFromMps(-5, Units::mph));
  EXPECT_FALSE(postedLimitFromMps(1e9f, Units::mph));
  EXPECT_FALSE(postedLimitFromMps(std::numeric_limits<float>::quiet_NaN(), Units::mph));
}

TEST(LimitSign, KmhLimitsAreTheMphSignsConverted) {
  EXPECT_EQ(postedLimitFromMps(31.29f, Units::kmh), 113);  // 70 mph
  EXPECT_EQ(postedLimitFromMps(15.65f, Units::kmh), 56);   // 35 mph
  EXPECT_EQ(postedLimitFromMps(11.0f, Units::kmh), 40);    // 25 mph, not 11 m/s
  EXPECT_FALSE(postedLimitFromMps(0, Units::kmh));
}

TEST(LimitSign, InKmhOutFromEightBelowAndPinkFromTheNextNumber) {
  for (int kmh = 1; kmh < 150; ++kmh) {
    Drive r{.units = Units::kmh};
    r.go(500, kmh, 72);
    EXPECT_EQ(r.s.out(), kmh >= 64 ? 1 : 0) << kmh;
    EXPECT_EQ(r.s.over(), kmh > 72) << kmh;
  }
}

TEST(LimitSign, OutFromFiveBelowTheLimitAndAbove) {
  for (int mph = 1; mph < 90; ++mph) {
    Drive r;
    r.go(500, mph, 45);
    EXPECT_EQ(r.s.out(), mph >= 40 ? 1 : 0) << mph;
  }
}

TEST(LimitSign, SlidesOutAndBack) {
  Drive r;
  r.go(100, 30, 45);
  r.go(110, 45, 45);
  EXPECT_GT(r.s.out(), 0.5f);
  EXPECT_LT(r.s.out(), 1);
  r.go(200, 45, 45);
  EXPECT_EQ(r.s.out(), 1);
  r.go(500, 30, 45);
  EXPECT_EQ(r.s.out(), 1);  // a moment's grace
  r.go(1000, 30, 45);
  EXPECT_EQ(r.s.out(), 0);
}

TEST(LimitSign, DoesNotFlapAroundTheThreshold) {
  Drive r;
  r.go(500, 41, 45);
  for (int i = 0; i < 20; ++i) {
    r.go(200, 39, 45), r.go(200, 40, 45);
    EXPECT_EQ(r.s.out(), 1);
  }
}

TEST(LimitSign, HiddenWithoutALimitAndAtRest) {
  Drive r;
  r.go(1000, 60, std::nullopt);
  EXPECT_EQ(r.s.out(), 0);
  r.go(1000, 0, 5);
  EXPECT_EQ(r.s.out(), 0);
  r.go(500, 60, 45);
  EXPECT_EQ(r.s.out(), 1);
  r.go(4500, 60, std::nullopt);  // off the road
  EXPECT_EQ(r.s.out(), 0);
}

TEST(LimitSign, KeepsTheLimitThroughJunctions) {
  Drive r;
  r.go(500, 50, 45);
  for (int i = 0; i < 10; ++i) {
    for (int ms = 0; ms < 2300; ms += 100) {  // the longest gap in a real drive was 2.2 s
      r.go(100, 50, std::nullopt);
      EXPECT_EQ(r.s.out(), 1);
      EXPECT_TRUE(r.s.over());
    }
    r.go(500, 50, 45);
  }
  r.go(3100, 50, std::nullopt);
  EXPECT_FALSE(r.s.over());
  EXPECT_LT(r.s.out(), 1 + 1e-6f);
  r.go(1000, 50, std::nullopt);
  EXPECT_EQ(r.s.out(), 0);
}

TEST(LimitSign, OverOnlyAboveTheLimit) {
  Drive r;
  r.go(1000, 90, std::nullopt);
  EXPECT_FALSE(r.s.over());  // no limit, nothing to exceed
  r.go(500, 45, 45);
  EXPECT_FALSE(r.s.over());
  r.go(10, 46, 45);
  EXPECT_TRUE(r.s.over());
  r.go(200, 45, 45);
  EXPECT_TRUE(r.s.over());  // no flicker around the limit
  r.go(200, 45, 45);
  EXPECT_FALSE(r.s.over());
  r.go(1000, 45, 30);  // onto a slower road
  EXPECT_TRUE(r.s.over());
  r.go(1000, 45, 55);
  EXPECT_FALSE(r.s.over());
}

TEST(LimitSign, IgnoresAPassingRoadButTakesTheNextOne) {
  Drive r;
  r.go(500, 50, 45);
  r.go(100, 50, 30);
  EXPECT_EQ(r.s.limit(), 45);
  r.go(300, 50, 45);
  EXPECT_EQ(r.s.limit(), 45);
  r.go(500, 50, 55);
  EXPECT_EQ(r.s.limit(), 55);
}

TEST(LimitSign, KmhLimitsCanBeRoundedToTens) {
  const auto rounded = [](int mph) { return postedLimitFromMps(mph / 2.23694f, Units::kmh, true).value_or(-1); };
  EXPECT_EQ(rounded(5), 10);
  EXPECT_EQ(rounded(35), 60);
  EXPECT_EQ(rounded(45), 70);
  EXPECT_EQ(rounded(65), 100);
  EXPECT_EQ(rounded(70), 110);
  for (int mph = 5; mph <= 120; mph += 5) {
    EXPECT_EQ(rounded(mph) % 10, 0) << mph;
    EXPECT_LE(std::abs(rounded(mph) - mph * 1.609344f), 5.0f) << mph;
    EXPECT_EQ(postedLimitFromMps(mph / 2.23694f, Units::mph, true), mph);  // never touches mph
  }
}

TEST(LimitSign, CanStayOutWheneverThereIsALimit) {
  LimitSign s;
  std::uint64_t t = 1000;
  const auto go = [&](int ms, int speed, std::optional<int> limit) {
    for (int i = 0; i < ms; i += 10) s.update(t += 10, speed, limit, Units::mph, 0, true);
  };
  go(500, 10, 45);
  EXPECT_EQ(s.out(), 1);
  go(3000, 0, 45);  // waiting at a light
  EXPECT_EQ(s.out(), 1);
  go(5000, 30, std::nullopt);  // off the road
  EXPECT_EQ(s.out(), 0);
}

TEST(LimitSign, LeewayMovesTheColourNotTheSign) {
  for (int mph = 1; mph < 90; ++mph) {
    LimitSign s;
    for (std::uint64_t t = 1000; t < 1500; t += 10) s.update(t, mph, 45, Units::mph, 5);
    EXPECT_EQ(s.over(), mph > 50) << mph;
    EXPECT_EQ(s.out(), mph >= 40 ? 1 : 0) << mph;
  }
}

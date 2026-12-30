#include <gtest/gtest.h>

#include <limits>

#include "core/speed.h"

TEST(Speed, ConvertsToWholeMph) {
  EXPECT_EQ(speedFromMps(0.0f, Units::mph), 0);
  EXPECT_EQ(speedFromMps(0.13f, Units::mph), 0);  // engine creep at rest
  EXPECT_EQ(speedFromMps(26.8224f, Units::mph), 60);
  EXPECT_EQ(speedFromMps(44.704f, Units::mph), 100);
  EXPECT_EQ(speedFromMps(5000.0f, Units::mph), 999);
}

TEST(Speed, BadNumbersShowZero) {
  EXPECT_EQ(speedFromMps(std::numeric_limits<float>::quiet_NaN(), Units::mph), 0);
  EXPECT_EQ(speedFromMps(std::numeric_limits<float>::infinity(), Units::mph), 0);
  EXPECT_EQ(speedFromMps(-3.0f, Units::mph), 0);
}

TEST(Speed, ConvertsToWholeKmh) {
  EXPECT_EQ(speedFromMps(0.13f, Units::kmh), 0);
  EXPECT_EQ(speedFromMps(27.7778f, Units::kmh), 100);
  EXPECT_EQ(speedFromMps(26.8224f, Units::kmh), 97);  // 60 mph
  EXPECT_EQ(speedFromMps(5000.0f, Units::kmh), 999);
}

TEST(Speed, Text) {
  EXPECT_EQ(speedText(57, Units::mph), "57 mph");
  EXPECT_EQ(speedText(92, Units::kmh), "92 km/h");
}

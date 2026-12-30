#include <gtest/gtest.h>

#include <vector>

#include "core/cover.h"

TEST(Cover, IconsReachingInCount) {
  const std::vector<Icon> i{{50, 50, 20}};
  EXPECT_TRUE(coversRect(i, 60, 40, 100, 60));
  EXPECT_TRUE(coversRect(i, 0, 0, 100, 100));
  EXPECT_FALSE(coversRect(i, 71, 40, 100, 60));
  EXPECT_FALSE(coversRect(i, 65, 65, 100, 100));  // only the icon's box would touch the corner
  EXPECT_TRUE(coversCircle(i, 95, 50, 30));
  EXPECT_FALSE(coversCircle(i, 101, 50, 30));
  EXPECT_FALSE(coversRect({}, 0, 0, 100, 100));
}

TEST(Cover, FadesOutHoldsAndComesBack) {
  Fade f;
  std::uint64_t now = 1000;
  f.update(now, false, 0.35f);
  EXPECT_EQ(f.opacity(), 1);
  f.update(now += 16, true, 0.35f);
  EXPECT_LT(f.opacity(), 1);
  EXPECT_GT(f.opacity(), 0.35f);  // eased, not a jump
  for (int i = 0; i < 20; ++i) f.update(now += 16, true, 0.35f);
  EXPECT_FLOAT_EQ(f.opacity(), 0.35f);
  for (int i = 0; i < 20; ++i) f.update(now += 16, false, 0.35f);  // 320 ms: still held
  EXPECT_FLOAT_EQ(f.opacity(), 0.35f);
  for (int i = 0; i < 20; ++i) f.update(now += 16, false, 0.35f);
  EXPECT_EQ(f.opacity(), 1);
}

TEST(Cover, FullOpacityNeverFades) {
  Fade f;
  for (int i = 0; i < 50; ++i) f.update(1000 + 16 * i, true, 1);
  EXPECT_EQ(f.opacity(), 1);
}

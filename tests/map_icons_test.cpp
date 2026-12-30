#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstring>
#include <limits>
#include <vector>

#include "game/addresses.h"
#include "game/map_icons.h"

namespace {

using Buf = std::vector<std::uint8_t>;
std::uintptr_t at(const Buf& b) { return reinterpret_cast<std::uintptr_t>(b.data()); }
template <class T>
void put(Buf& b, std::size_t off, T v) { std::memcpy(b.data() + off, &v, sizeof v); }

// A map seen straight from above, one unit per metre, with the player in the middle of a
// 764 x 496 frame: the map itself reaches 302 to each side and 168 up and down.
struct Game {
  std::uintptr_t poolPointer = 0;
  Buf cm = Buf(0x400), viewport = Buf(0x20000);
  Buf pool = Buf(map_icon::kStride * map_icon::kMaxRecords);
  std::uint64_t now = 0;
  Game() {
    static std::uint64_t clock = 0;
    now = clock += 100000;  // past any earlier test's cache
    poolPointer = at(pool);
    put(cm, minimap::kViewport, at(viewport));
    std::array<float, 16> view{1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, -1000, -2000, 0, 1};
    std::array<float, 16> projection{2 / 764.0f, 0, 0, 0, 0, 2 / 496.0f, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    put(viewport, map_camera::kView, view);
    put(viewport, map_camera::kProjection, projection);
    put(viewport, map_camera::kPlayer, std::array<float, 3>{1000, 2000, 5});
    for (std::uint32_t i = 0; i < map_icon::kMaxRecords; ++i)
      put(pool, i * map_icon::kStride + map_icon::kIndex, std::uint16_t{0xFFFF});  // all free
  }
  // The game image's base, as if the pool's pointer were where the game has it.
  std::uintptr_t base() const { return reinterpret_cast<std::uintptr_t>(&poolPointer) - rva::kIconPool; }
  // An icon this far east and north of the player.
  void add(std::uint16_t i, float east, float north, std::uint8_t flags, std::uint8_t kind,
           float range, std::uint32_t plate = 0xFF111111) {
    const std::size_t r = i * map_icon::kStride;
    put(pool, r + map_icon::kIndex, i);
    put(pool, r + map_icon::kPosition, std::array<float, 3>{1000 + east, 2000 + north, 9});
    put(pool, r + map_icon::kDistanceSq, east * east + north * north);
    put(pool, r + map_icon::kRangeSq, range * range);
    put(pool, r + map_icon::kPlate, plate);
    put(pool, r + map_icon::kFlags, flags);
    put(pool, r + map_icon::kKind, kind);
  }
  // Without the compass, which is always the last one.
  std::vector<Icon> read() {
    const auto s = readMapIcons(base(), at(cm), {764, 496}, now += 1000);
    EXPECT_FALSE(s.empty());
    std::vector<Icon> v(s.begin(), s.end());
    if (!v.empty()) v.pop_back();
    return v;
  }
};

constexpr float kFar = 1e12f;

}  // namespace

TEST(MapIcons, ProjectsAnIconOntoTheFrame) {
  Game g;
  g.add(7, 100, 50, 0x93, 0x18, 150);
  const auto v = g.read();
  ASSERT_EQ(v.size(), 1u);
  EXPECT_NEAR(v[0].x, 382 + 100, 0.1);
  EXPECT_NEAR(v[0].y, 248 - 50, 0.1);
}

TEST(MapIcons, KeepsSomeAtTheEdgeOnTheLineFromTheArrow) {
  Game g;
  g.add(1, 604, 100, 0x83, 0x10, 700);  // twice as far as the map's right edge
  g.add(2, 200, -10, 0x93, 0x18, 150 * 2);
  // Off the map, and not ones that stay at the edge:
  g.add(3, 310, 0, 0x93, 0x18, 400);
  g.add(4, 0, -180, 0x83, 0x10, 199);  // a shop with a short range
  g.add(5, 310, 0, 0x03, 0x00, kFar);  // the player's own car
  const auto v = g.read();
  ASSERT_EQ(v.size(), 2u);
  EXPECT_NEAR(v[0].x, 684, 0.1);
  EXPECT_NEAR(v[0].y, 248 - 50, 0.1);
  EXPECT_NEAR(v[1].x, 582, 0.1);
}

TEST(MapIcons, LeavesOutWhatTheGameDoesNotDraw) {
  Game g;
  g.add(1, 100, 0, 0x83, 0x10, 90);                             // too far to show
  g.add(2, 145, 0, 0x93, 0x18, 150);                            // faded out at its range's end
  g.add(3, 50, 0, 0x93, 0x00, kFar);                            // a dot
  g.add(4, 50, 0, 0x83, 0x50, kFar, map_icon::kPlateGrey);      // not available
  g.add(5, 900, 0, 0x83, 0x10, kFar);                           // beyond the edge's reach
  g.add(6, 500, 0, 0x03, 0x10, kFar);                           // a home, not near
  g.add(8, std::numeric_limits<float>::quiet_NaN(), 0, 0x83, 0x10, kFar);
  g.add(9, 50, 0, 0x83, 0x10, 100);
  put(g.pool, 9 * map_icon::kStride + map_icon::kIndex, std::uint16_t{10});  // a freed record
  EXPECT_TRUE(g.read().empty());
  g.add(6, 200, 0, 0x03, 0x10, kFar);  // the home, near
  EXPECT_EQ(g.read().size(), 1u);
}

TEST(MapIcons, TheCompassIsAlwaysAtTheEdge) {
  Game g;
  const auto s = readMapIcons(g.base(), at(g.cm), {764, 496}, g.now += 1000);
  ASSERT_EQ(s.size(), 1u);
  EXPECT_NEAR(s[0].x, 382, 0.1);
  EXPECT_NEAR(s[0].y, 80, 0.1);
}

TEST(MapIcons, BadMemoryGivesNoIconsRatherThanACrash) {
  Game g;
  EXPECT_TRUE(readMapIcons(g.base(), 0, {764, 496}, g.now += 1000).empty());
  EXPECT_TRUE(readMapIcons(g.base(), at(g.cm), {0, 0}, g.now += 1000).empty());
  g.add(1, 50, 0, 0x83, 0x10, 100);
  g.poolPointer = 0x10;
  EXPECT_TRUE(g.read().empty());
  put(g.viewport, map_camera::kView, std::array<float, 16>{});
  EXPECT_TRUE(readMapIcons(g.base(), at(g.cm), {764, 496}, g.now += 1000).empty());
}

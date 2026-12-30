#include "game/map_icons.h"

#include <algorithm>
#include <cmath>
#include <cstring>
#include <vector>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

constexpr std::uint64_t kRefreshMs = 250;      // how often the records are read again
constexpr float kMargin = 80;                  // from the frame's edges to the map's
constexpr float kIconRadius = 21;
constexpr float kCompassRadius = 26;
constexpr float kFarthest = 800;               // metres; nothing farther is kept at the edge
constexpr float kFarthestHome = 300;           // the same for icons without kFlagFar
constexpr float kEdgeRange = 200;              // icons with a shorter range are not kept there
constexpr float kFadedOut = 0.9f;              // of the squared range: all but invisible beyond

struct Vec4 { float x, y, z, w; };
using Matrix = std::array<float, 16>;
struct Place { float x, y; bool insideOnly; };

struct Cache {
  std::uintptr_t pool = 0;
  std::uint64_t readMs = 0;
  std::vector<Place> places;
  std::vector<Icon> icons;
} cache;

Vec4 mul(const Vec4& v, const Matrix& m) {
  const auto c = [&](int i) { return v.x * m[i] + v.y * m[4 + i] + v.z * m[8 + i] + v.w * m[12 + i]; };
  return {c(0), c(1), c(2), c(3)};
}

float dot(const Vec4& a, const Vec4& b) { return a.x * b.x + a.y * b.y + a.z * b.z + a.w * b.w; }

void readPlaces(std::uintptr_t pool) {
  using namespace map_icon;
  cache.places.clear();
  // The part of a record that is used, in one copy.
  std::array<std::uint8_t, kIndex + 2 - kPosition> r;
  const auto field = [&r](std::uint32_t offset, auto& out) {
    std::memcpy(&out, r.data() + (offset - kPosition), sizeof out);
  };
  for (std::uint32_t i = 0; i < kMaxRecords; ++i) {
    if (!safeCopy(r.data(), reinterpret_cast<const void*>(pool + i * kStride + kPosition), r.size())) break;
    std::uint16_t index;
    field(kIndex, index);
    if (index != i) continue;
    float x, y, distanceSq, rangeSq;
    std::uint32_t plate;
    std::uint8_t flags, kind;
    field(kPosition, x);
    field(kPosition + 4, y);
    field(kDistanceSq, distanceSq);
    field(kRangeSq, rangeSq);
    field(kPlate, plate);
    field(kFlags, flags);
    field(kKind, kind);
    if (!std::isfinite(x) || !std::isfinite(y) || (x == 0 && y == 0) || plate == kPlateGrey) continue;
    if ((flags & kFlagInsideOnly) && !(kind & kKindPlace)) continue;
    const bool insideOnly = (flags & kFlagInsideOnly) || !(kind & kKindEdge) || !(rangeSq > kEdgeRange * kEdgeRange);
    const float farthest = insideOnly || (flags & kFlagFar) ? kFarthest : kFarthestHome;
    // Written so that a NaN is left out.
    if (!(distanceSq < farthest * farthest && distanceSq < kFadedOut * rangeSq)) continue;
    cache.places.push_back({x, y, insideOnly});
  }
}

}  // namespace

std::span<const Icon> readMapIcons(std::uintptr_t base, std::uintptr_t minimap,
                                   std::array<float, 2> frame, std::uint64_t nowMs) {
  cache.icons.clear();
  std::uintptr_t viewport = 0, pool = 0;
  std::array<float, 3> player;
  Matrix view, projection;
  if (!readAt(minimap + minimap::kViewport, viewport) || !viewport ||
      !readAt(viewport + map_camera::kPlayer, player) || !readAt(viewport + map_camera::kView, view) ||
      !readAt(viewport + map_camera::kProjection, projection) ||
      !(frame[0] > 2 * kMargin && frame[1] > 2 * kMargin))
    return {};
  if (!readAt(base + rva::kIconPool, pool)) pool = 0;
  if (pool != cache.pool || nowMs - cache.readMs >= kRefreshMs) {
    cache.pool = pool;
    cache.readMs = nowMs;
    readPlaces(pool);
  }

  // Everything lies at the player's height. Four planes in clip space bound the map: `inside`
  // is negative past them.
  const auto clip = [&](float x, float y) { return mul(mul({x, y, player[2], 1}, view), projection); };
  const float ex = 1 - 2 * kMargin / frame[0], ey = 1 - 2 * kMargin / frame[1];
  const std::array<Vec4, 4> planes{{{1, 0, 0, ex}, {-1, 0, 0, ex}, {0, 1, 0, ey}, {0, -1, 0, ey}}};
  const Vec4 from = clip(player[0], player[1]);
  const auto add = [&](const Place& p, float radius) {
    const Vec4 to = clip(p.x, p.y);
    float t = 1;  // how far along the line from the arrow it is still on the map
    for (const Vec4& plane : planes) {
      const float a = dot(plane, from), b = dot(plane, to);
      if (!(a > 0)) return;  // the arrow itself is off the map: not a camera we know
      if (b < 0) t = std::min(t, a / (a - b));
    }
    if (t < 1 && p.insideOnly) return;
    const float w = from.w + (to.w - from.w) * t;
    const float x = (from.x + (to.x - from.x) * t) / w, y = (from.y + (to.y - from.y) * t) / w;
    if (!std::isfinite(x) || !std::isfinite(y)) return;
    cache.icons.push_back({(x + 1) * frame[0] / 2, (1 - y) * frame[1] / 2, radius});
  };
  for (const Place& p : cache.places) add(p, kIconRadius);
  add({player[0], player[1] + 10000, false}, kCompassRadius);  // the N, always at the edge
  return cache.icons;
}

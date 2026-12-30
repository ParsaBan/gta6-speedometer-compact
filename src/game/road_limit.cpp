#include "game/road_limit.h"

#ifdef _WIN32
#include <windows.h>
#else
#include "linux/host.h"
#endif

#include <cmath>
#include <limits>

#include "game/addresses.h"
#include "game/safe_mem.h"

namespace {

// The game's own read-only lookups, guarded like every other read.
#ifdef _WIN32
std::uintptr_t findNode(const RoadFns& fns, std::uint32_t id) {
  __try {
    const std::uintptr_t route = fns.vehicleRoute(id);
    return route ? fns.routeRoadNode(route) : 0;
  } __except (GetExceptionCode() == EXCEPTION_ACCESS_VIOLATION ? EXCEPTION_EXECUTE_HANDLER
                                                               : EXCEPTION_CONTINUE_SEARCH) {
    return 0;
  }
}
#else
std::uintptr_t findNode(const RoadFns& fns, std::uint32_t id) {
  struct Call {
    const RoadFns& fns;
    std::uint32_t id;
    std::uintptr_t node;
  } call{fns, id, 0};
  const bool ok = runGuarded(
      [](std::uintptr_t arg) {
        Call& c = *reinterpret_cast<Call*>(arg);
        const std::uintptr_t route = c.fns.vehicleRoute(c.id);
        c.node = route ? c.fns.routeRoadNode(route) : 0;
      },
      reinterpret_cast<std::uintptr_t>(&call));
  return ok ? call.node : 0;
}
#endif

}  // namespace

float halfToFloat(std::uint16_t h) {
  const int exponent = (h >> 10) & 31, fraction = h & 1023;
  const float sign = (h & 0x8000) ? -1.0f : 1.0f;
  if (exponent == 31) return std::numeric_limits<float>::quiet_NaN();  // infinity too: no use here
  return sign * (exponent ? std::ldexp(1024.0f + fraction, exponent - 25)
                          : std::ldexp(static_cast<float>(fraction), -24));
}

float readRoadLimitMps(std::uintptr_t base, const RoadFns& fns) {
  std::uintptr_t veh = 0;
  std::uint32_t id = 0;
  if (!readAt(base + rva::kPlayerVehicle, veh) || !readAt(veh + 0x9C, id)) return 0;
  const std::uintptr_t node = findNode(fns, id);
  std::uint8_t flags = 0;
  std::uint16_t limit = 0;
  if (!node || !readAt(node + road_node::kFlags, flags) || (flags & road_node::kNoStreet) ||
      !readAt(node + road_node::kSpeedLimit, limit))
    return 0;
  const float mps = halfToFloat(limit);
  return std::isfinite(mps) && mps > 0 ? mps : 0;
}

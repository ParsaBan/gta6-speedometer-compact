#include "game/mod.h"

#include <windows.h>

#include <array>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <optional>

#include "game/addresses.h"
#include "game/gauge_render.h"
#include "game/hookset.h"
#include "game/map_icons.h"
#include "game/minimap_driver.h"
#include "game/player_vehicle.h"
#include "game/ring_hud.h"
#include "game/road_limit.h"
#include "plugin/log.h"

namespace {

using MinimapFn = void (*)(void*);

std::uintptr_t gBase = 0;
MinimapFn gOrigTick = nullptr;
MinimapFn gOrigAltimeter = nullptr;
std::atomic<int> gMarginRight{-1};
std::atomic<int> gMarginBottom{-1};
std::atomic<float> gIconOpacity{0.35f};
std::optional<MinimapDriver> gDriver;  // the plain text, where the ring cannot be used
std::optional<RingHud> gRing;
RoadFns gRoad{};
HookSet gHooks;

void onMinimapTick(void* cm) {
  const auto addr = reinterpret_cast<std::uintptr_t>(cm);
  const Margins margins{gMarginRight.load(std::memory_order_relaxed),
                        gMarginBottom.load(std::memory_order_relaxed)};
  const std::uint64_t now = GetTickCount64();
  std::optional<float> mps = readPlayerVehicleSpeed(gBase);
  if (gRing) {
    gRing->setIconOpacity(gIconOpacity.load(std::memory_order_relaxed));
    const float limit = mps ? readRoadLimitMps(gBase, gRoad) : 0;
    if (gRing->tick(addr, mps, limit, margins, now)) mps.reset();
  }
  gDriver->beginTick(addr, mps, margins, now);
  gOrigTick(cm);
  gDriver->endTick(addr);
}

void onUpdateAltimeter(void* cm) {
  if (!gDriver->updateAltimeter(reinterpret_cast<std::uintptr_t>(cm))) gOrigAltimeter(cm);
}

template <class F>
F gameFn(const rva::Fn& f) {
  return reinterpret_cast<F>(gBase + f.rva);
}

}  // namespace

void modSetMargins(const Margins& m) {
  gMarginRight.store(m.right, std::memory_order_relaxed);
  gMarginBottom.store(m.bottom, std::memory_order_relaxed);
}

void modSetIconOpacity(float opacity) { gIconOpacity.store(opacity, std::memory_order_relaxed); }

bool modStart(const ImageInfo& image, Style style, const Margins& margins) {
  gBase = image.base;
  modSetMargins(margins);
  for (const rva::Fn& f : rva::kAll) {
    rva::Bytes16 live;
    std::memcpy(live.data(), reinterpret_cast<const void*>(gBase + f.rva), live.size());
    if (!codeMatches(live, f.bytes)) {
      char b[96];
      std::snprintf(b, sizeof b, "unexpected code at rva 0x%08X: mod idle", f.rva);
      logLine(b);
      return false;
    }
  }
  gDriver.emplace(
      GameFns{gameFn<void (*)(void*, const char*)>(rva::kSetText),
              gameFn<void (*)(void*, std::uint8_t)>(rva::kSetVisible),
              gameFn<void (*)(void*, std::uint8_t)>(rva::kSetHorizonHidden),
              gameFn<void (*)(void*, std::uint8_t, std::uint32_t)>(rva::kSetShowAltimeter),
              gameFn<void (*)(void*)>(rva::kInvalidateLayout)},
      [](const std::string& s) { logLine(s); });
  const RenderFns render{gameFn<void (*)(void*, void*)>(rva::kWidgetRender),
                         gameFn<std::uint8_t (*)(void*)>(rva::kNodeValid),
                         gameFn<void (*)(void*, std::uint64_t)>(rva::kReserveBytes),
                         gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowFills),
                         gameFn<void (*)(void*, void*, std::uint64_t)>(rva::kGrowStrokes),
                         gameFn<void (*)(void*, void*)>(rva::kSetNodePath),
                         gBase + rva::kShapeAllocator,
                         gBase + rva::kPathVtable};
  if (gaugeRenderInit(render, gBase + rva::kShapeVtable, gBase + rva::kShapeRender.rva)) {
    gRoad = {gameFn<std::uintptr_t (*)(std::uint32_t)>(rva::kVehicleRoute),
             gameFn<std::uintptr_t (*)(std::uintptr_t)>(rva::kRouteRoadNode)};
    gRing.emplace(RingFns{gameFn<void* (*)()>(rva::kNewShape), gameFn<void* (*)()>(rva::kNewText),
                          gameFn<std::uint8_t (*)(void*, void*, std::uint32_t)>(rva::kInsertChild),
                          gameFn<void (*)(void*, std::uint32_t)>(rva::kMarkDirty),
                          gameFn<void (*)(void*, std::uint8_t)>(rva::kSetVisible),
                          gameFn<void (*)(void*, const char*)>(rva::kSetText),
                          gameFn<void (*)(void*)>(rva::kInvalidateLayout),
                          gameFn<void* (*)(void*, std::uint32_t)>(rva::kHeapEnter),
                          gameFn<void (*)(std::uintptr_t)>(rva::kHeapLeave),
                          gameFn<void* (*)(std::uint64_t, std::uint64_t)>(rva::kHeapAlloc),
                          &gaugeRenderAdopt, &gaugeRenderSet, &gaugeRenderCount,
                          gameFn<void (*)(void*, std::uint8_t)>(rva::kSetOpacity),
                          [](std::uintptr_t cm, std::array<float, 2> frame, std::uint64_t now) {
                            return readMapIcons(gBase, cm, frame, now);
                          }},
                  style == Style::ringWithLimitSign, [](const std::string& s) { logLine(s); });
  } else {
    logLine("shape widgets not as expected: using the plain text");
  }
  const std::array specs{
      HookSpec{rva::kMinimapTick.rva, rva::kMinimapTick.bytes,
               reinterpret_cast<void*>(&onMinimapTick), reinterpret_cast<void**>(&gOrigTick)},
      HookSpec{rva::kUpdateAltimeter.rva, rva::kUpdateAltimeter.bytes,
               reinterpret_cast<void*>(&onUpdateAltimeter),
               reinterpret_cast<void**>(&gOrigAltimeter)}};
  if (!gHooks.install(gBase, image.size, specs)) {
    logLine("hooks not installed: mod idle");
    return false;
  }
  logLine("hooks installed");
  return true;
}

#include <algorithm>
#include <atomic>
#include <cstddef>
#include <iterator>
#include <span>

#include "game/image.h"
#include "game/mod.h"
#include "linux/host.h"
#include "plugin/log.h"

namespace {

// The settings, shown in the loader's own menu. It stores them and calls back on a change.
std::atomic<std::int64_t> gRight{-1}, gBottom{-1}, gOpacity{35}, gLeeway{0}, gSize{100};
std::atomic<bool> gFade{true}, gSpeedometer{true}, gSpeedLimit{true}, gKmh{false}, gRound{false}, gAlways{false};
std::atomic<std::uint32_t> gRingColour{0}, gOverColour{1};  // places in the list

const pengvin_utf8_t kColourNames[]{
    PENGVIN_UTF8_LIT("Teal"),   PENGVIN_UTF8_LIT("Pink"),   PENGVIN_UTF8_LIT("Blue"), PENGVIN_UTF8_LIT("Green"),
    PENGVIN_UTF8_LIT("Yellow"), PENGVIN_UTF8_LIT("Orange"), PENGVIN_UTF8_LIT("Red"),  PENGVIN_UTF8_LIT("White")};
constexpr std::uint32_t kColours[]{kTeal,      kPink,      0xFF4AA8FF, 0xFF6BE36B,
                                   0xFFFFD23F, 0xFFFF9F2E, 0xFFFF4B4B, 0xFFF9F9F9};
static_assert(std::size(kColourNames) == std::size(kColours));

void apply() {
  modSetShown({gSpeedometer, gSpeedLimit});
  modSetUnits(gKmh ? Units::kmh : Units::mph);
  modSetRoundLimits(gRound);
  const auto colour = [](std::uint32_t i, std::uint32_t normal) { return i < std::size(kColours) ? kColours[i] : normal; };
  modSetTuning({.alwaysLimit = gAlways,
                .leeway = static_cast<int>(std::clamp<std::int64_t>(gLeeway, 0, 50)),
                .size = static_cast<float>(std::clamp<std::int64_t>(gSize, 50, 200)) / 100,
                .ring = colour(gRingColour, kTeal),
                .over = colour(gOverColour, kPink)});
  modSetMargins({static_cast<int>(gRight.load()), static_cast<int>(gBottom.load())});
  modSetIconOpacity(gFade ? static_cast<float>(gOpacity.load()) / 100 : 1.0f);
}

template <std::atomic<std::int64_t>& Value>
void addInt(const pengvin_config_api_t& c, pengvin_utf8_t key, pengvin_utf8_t label,
            pengvin_utf8_t about, std::int64_t least, std::int64_t most, std::int64_t step) {
  const auto id = c.register_int(
      c.ctx, key, label, about, Value.load(), least, most, step,
      [](std::uintptr_t, pengvin_config_id_t, std::int64_t v) {
        Value = v;
        apply();
      },
      0);
  if (id) Value = c.get_int(c.ctx, id);
}

template <std::atomic<bool>& Value>
void addBool(const pengvin_config_api_t& c, pengvin_utf8_t key, pengvin_utf8_t label, pengvin_utf8_t about) {
  const auto id = c.register_bool(
      c.ctx, key, label, about, Value.load(),
      [](std::uintptr_t, pengvin_config_id_t, bool on) {
        Value = on;
        apply();
      },
      0);
  if (id) Value = c.get_bool(c.ctx, id);
}

template <std::atomic<std::uint32_t>& Value>
void addColour(const pengvin_config_api_t& c, pengvin_utf8_t key, pengvin_utf8_t label, pengvin_utf8_t about) {
  const auto id = c.register_choice(
      c.ctx, key, label, about, kColourNames, std::size(kColourNames), Value.load(),
      [](std::uintptr_t, pengvin_config_id_t, std::uint32_t i) {
        Value = i;
        apply();
      },
      0);
  if (id) Value = c.get_choice(c.ctx, id);
}

void addSettings(const pengvin_config_api_t& c) {
  addBool<gSpeedometer>(c, PENGVIN_UTF8_LIT("show_speedometer"), PENGVIN_UTF8_LIT("Show speedometer"),
                        PENGVIN_UTF8_LIT("The ring with your speed."));
  addBool<gSpeedLimit>(c, PENGVIN_UTF8_LIT("show_speed_limit"), PENGVIN_UTF8_LIT("Show speed limit"),
                       PENGVIN_UTF8_LIT("The sign that appears near the road's limit."));
  addBool<gKmh>(c, PENGVIN_UTF8_LIT("use_kmh"), PENGVIN_UTF8_LIT("Use km/h"),
                PENGVIN_UTF8_LIT("For the speed and the limit. Off is mph."));
  addBool<gRound>(c, PENGVIN_UTF8_LIT("round_limits"), PENGVIN_UTF8_LIT("Round km/h limits"),
                  PENGVIN_UTF8_LIT("To the nearest 10, so 110 instead of 113."));
  addBool<gAlways>(c, PENGVIN_UTF8_LIT("always_show_limit"), PENGVIN_UTF8_LIT("Always show speed limit"),
                   PENGVIN_UTF8_LIT("Not just near the limit or over it."));
  addInt<gLeeway>(c, PENGVIN_UTF8_LIT("limit_leeway"), PENGVIN_UTF8_LIT("Leeway over the limit"),
                  PENGVIN_UTF8_LIT("How far over you can go before the ring changes color."), 0, 50, 1);
  addInt<gSize>(c, PENGVIN_UTF8_LIT("size"), PENGVIN_UTF8_LIT("Size"), PENGVIN_UTF8_LIT("In percent."), 50, 200, 5);
  addColour<gRingColour>(c, PENGVIN_UTF8_LIT("ring_color"), PENGVIN_UTF8_LIT("Ring color"),
                         PENGVIN_UTF8_LIT("Up to the limit."));
  addColour<gOverColour>(c, PENGVIN_UTF8_LIT("over_color"), PENGVIN_UTF8_LIT("Color over the limit"),
                         PENGVIN_UTF8_LIT("When you go too fast."));
  addInt<gRight>(c, PENGVIN_UTF8_LIT("margin_right"), PENGVIN_UTF8_LIT("Distance from the right"),
                 PENGVIN_UTF8_LIT("From the minimap's right edge. -1 is the normal place."), -1, 4000, 1);
  addInt<gBottom>(c, PENGVIN_UTF8_LIT("margin_bottom"), PENGVIN_UTF8_LIT("Distance from the bottom"),
                  PENGVIN_UTF8_LIT("From the minimap's bottom edge. -1 is the normal place."), -1, 4000, 1);
  addBool<gFade>(c, PENGVIN_UTF8_LIT("fade_over_icons"), PENGVIN_UTF8_LIT("Fade over map icons"),
                 PENGVIN_UTF8_LIT("Go see-through while a map icon is underneath."));
  addInt<gOpacity>(c, PENGVIN_UTF8_LIT("icon_opacity"), PENGVIN_UTF8_LIT("Opacity over map icons"),
                   PENGVIN_UTF8_LIT("In percent, while faded."), 0, 100, 5);
}

}  // namespace

extern "C" __attribute__((visibility("default"))) bool pengvin_mod_entry(
    const pengvin_host_api_t* host, pengvin_mod_callbacks_t* callbacks) try {
  // Everything used here is in version 1.1 of the interface, which ends before gpu_ext.
  if (!host || !callbacks || host->abi_version != PENGVIN_MOD_ABI_VERSION ||
      host->size < offsetof(pengvin_host_api_t, gpu_ext) || callbacks->size < sizeof *callbacks)
    return false;
  hostOpen(host);
  logLine("Speedometer 0.7.1 loaded: ring with speed limit sign");
  if (!imageMatches({reinterpret_cast<const std::byte*>(host->title_base), 0x400}, host->title_base)) {
    logLine("unknown game version: mod idle");
    hostClose();
    return false;
  }
  addSettings(host->config);
  if (!modStart({host->title_base, kTitleSizeOfImage}, Style::ringWithLimitSign,
                {static_cast<int>(gRight.load()), static_cast<int>(gBottom.load())})) {
    hostClose();
    return false;
  }
  apply();
  callbacks->shutdown = [](std::uintptr_t) {
    modStop();
    hostClose();
  };
  return true;
} catch (...) {
  return false;
}

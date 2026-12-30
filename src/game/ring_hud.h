#pragma once
#include <array>
#include <cstdint>
#include <functional>
#include <optional>
#include <span>
#include <string>

#include "core/cover.h"
#include "core/gauge.h"
#include "core/layout.h"
#include "core/limit_sign.h"
#include "core/speed.h"
#include "core/tuning.h"
#include "game/abi.h"

// The game's own functions the ring needs. Plain pointers so tests can stand in for them.
struct RingFns {
  void* (GAME_ABI *newShape)();
  void* (GAME_ABI *newText)();
  std::uint8_t (GAME_ABI *insertChild)(void* panel, void* child, std::uint32_t index);
  void (GAME_ABI *markDirty)(void* widget, std::uint32_t flags);
  void (GAME_ABI *setVisible)(void* widget, std::uint8_t visible);
  void (GAME_ABI *setText)(void* widget, const char* text);
  void (GAME_ABI *invalidateLayout)(void* widget);
  void* (GAME_ABI *heapEnter)(void* saved, std::uint32_t heap);  // writes the previous heap to `saved`
  void (GAME_ABI *heapLeave)(std::uintptr_t saved);
  void* (GAME_ABI *heapAlloc)(std::uint64_t align, std::uint64_t size);
  bool (*adopt)(std::uintptr_t shape);  // makes a shape widget paint the gauge
  void (*setLook)(const gauge::Look& look);
  std::uint32_t (*paintCount)();
  void (GAME_ABI *setOpacity)(void* widget, std::uint8_t percent);
  // The icons on this minimap now, in units from its frame's top left. Kept until the next call.
  std::span<const Icon> (*icons)(std::uintptr_t minimap, std::array<float, 2> frame,
                                 std::uint64_t nowMs);
};

// Shows the speed ring in the minimap's bottom right corner with three widgets of its own: the
// painted gauge, the number and its unit. They are added to the minimap's frame once, belong to
// it from then on, and are only hidden and shown after that. The game's widgets are read,
// never changed. One instance; call it from the minimap's own thread only.
class RingHud {
 public:
  using LogFn = std::function<void(const std::string&)>;
  RingHud(const RingFns& fns, bool withLimitSign, LogFn log)
      : fns_(fns), withLimitSign_(withLimitSign), log_(std::move(log)) {}

  // Before the game's minimap tick. `mps`: speed to show, or nothing to hide the ring.
  // False: the ring cannot be used on this minimap, show the speed some other way.
  bool tick(std::uintptr_t minimap, std::optional<float> mps, float limitMps,
            const Margins& margins, std::uint64_t nowMs);

  // How solid the ring and the sign are over a minimap icon, 0..1. 1 = no fading.
  void setIconOpacity(float opacity) { iconOpacity_ = opacity; }

  // Which of the two to show. The sign takes the ring's place when it is alone.
  void setShown(const Shown& shown) { shown_ = shown; }

  void setTuning(const Tuning& tuning) { tuning_ = tuning; }

  // `roundLimits`: limits in km/h to the nearest ten, for the sign and the pink bar alike.
  void setUnits(Units units, bool roundLimits = false) { units_ = units, roundLimits_ = roundLimits; }

 private:
  struct Label {
    std::uintptr_t widget = 0;
    std::string text;
    std::int16_t points = 0;
  };
  struct Slot {
    std::uintptr_t minimap = 0;
    std::uintptr_t panel = 0;  // the frame the widgets are in
    std::uintptr_t ring = 0;
    Label number, unit;
    LimitSign sign;
    Units units = Units::mph;
    bool roundLimits = false;
    Fade ringFade, signFade;
    std::uint8_t textOpacity = 100;
    gauge::Look look;
    bool shown = false;
    bool textShown = false;
    std::uint8_t onScreen = 0;  // the ring's own "shown" flag, a tick ago
    bool failed = false;
    bool painted = false;
    std::uint32_t paintsBefore = 0;
    std::uint64_t lastMs = 0;
    std::uint64_t unseenMs = 0;  // how long it should have been on screen without being
    std::uint64_t textMs = 0;
    int shownSpeed = -1;
    int loggedLimit = 0;
  };

  Slot* slotFor(std::uintptr_t minimap, bool create);
  bool attach(Slot& s, std::uintptr_t panel, std::uintptr_t gameText);
  void bind(Slot& s, std::uintptr_t panel, const std::uintptr_t (&widgets)[3]);
  void resize(std::uintptr_t ring);
  void place(std::uintptr_t widget, float right, float bottom);
  void setLabel(Label& l, const std::string& text, int points);
  void centre(const Label& l, float right, float bottom);
  void show(Slot& s, bool visible);
  void fade(Slot& s, std::uintptr_t minimap, float right, float bottom, std::uint64_t nowMs);
  bool working(Slot& s, std::uint64_t nowMs);
  void say(const std::string& line) const { if (log_) log_(line); }

  RingFns fns_;
  bool withLimitSign_;
  LogFn log_;
  float iconOpacity_ = 0.35f;
  Shown shown_;
  Tuning tuning_;
  Units units_ = Units::mph;
  bool roundLimits_ = false;
  std::array<Slot, 4> slots_{};
};

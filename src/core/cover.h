#pragma once
#include <cstdint>
#include <span>

// Which of the minimap's icons lie under the ring or the sign, and the fading that follows.
// All in UI units, in the coordinates of the minimap's frame.
struct Icon {
  float x = 0, y = 0;  // centre
  float radius = 0;
};

// Whether an icon reaches into a rectangle or a circle.
bool coversRect(std::span<const Icon> icons, float left, float top, float right, float bottom);
bool coversCircle(std::span<const Icon> icons, float x, float y, float radius);

// Eases between solid and see-through. Fades quickly when an icon arrives, and waits a moment
// before coming back so that icons passing by do not make it flicker.
class Fade {
 public:
  // `through`: the opacity over an icon, 0..1. 1 switches fading off.
  void update(std::uint64_t nowMs, bool covering, float through);
  float opacity() const { return opacity_; }

 private:
  static constexpr std::uint64_t kFadeMs = 180;
  static constexpr std::uint64_t kHoldMs = 350;

  float opacity_ = 1;
  std::uint64_t lastMs_ = 0;
  std::uint64_t coveredMs_ = 0;
  bool covered_ = false;
};

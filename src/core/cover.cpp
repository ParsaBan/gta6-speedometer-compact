#include "core/cover.h"

#include <algorithm>
#include <cmath>

bool coversRect(std::span<const Icon> icons, float left, float top, float right, float bottom) {
  return std::ranges::any_of(icons, [&](const Icon& i) {
    const float dx = i.x - std::clamp(i.x, left, right), dy = i.y - std::clamp(i.y, top, bottom);
    return dx * dx + dy * dy < i.radius * i.radius;
  });
}

bool coversCircle(std::span<const Icon> icons, float x, float y, float radius) {
  return std::ranges::any_of(icons, [&](const Icon& i) {
    return std::hypot(i.x - x, i.y - y) < i.radius + radius;
  });
}

void Fade::update(std::uint64_t nowMs, bool covering, float through) {
  const std::uint64_t dt = lastMs_ ? std::min<std::uint64_t>(nowMs - lastMs_, 100) : 0;
  lastMs_ = nowMs;
  if (covering) coveredMs_ = nowMs;
  covered_ = covering || (covered_ && nowMs - coveredMs_ < kHoldMs);
  through = std::clamp(through, 0.0f, 1.0f);
  const float target = covered_ ? through : 1.0f;
  const float step = static_cast<float>(dt) / static_cast<float>(kFadeMs);
  opacity_ = opacity_ < target ? std::min(target, opacity_ + step) : std::max(target, opacity_ - step);
}

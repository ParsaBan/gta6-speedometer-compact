#include "core/gauge.h"

#include <algorithm>
#include <cmath>
#include <string>

namespace gauge {
namespace {

constexpr std::uint32_t kDisc = 0xE6121016, kInk = 0xFF121016, kPlate = 0xFFF9F9F9;
constexpr std::uint32_t kTrack = 0xFF48444F;
constexpr float kRingRadius = 29, kRingWidth = 4, kFrom = 135, kSweep = 270;
constexpr float kSignOutline = 3;
constexpr float kSignW = kSignWidth - kSignOutline, kSignH = kHeight - kSignOutline;

// The colour with its own opacity scaled by `by`.
std::uint32_t faded(std::uint32_t argb, float by) {
  const auto a = std::lround(static_cast<float>(argb >> 24) * std::clamp(by, 0.0f, 1.0f));
  return static_cast<std::uint32_t>(a) << 24 | (argb & 0xFFFFFF);
}

void sign(ShapePainter& p, int limit, float opacity, float left) {
  const std::uint32_t plate = faded(kPlate, opacity), ink = faded(kInk, opacity);
  const float cx = left + kSignWidth / 2;
  const float top = kCentreY - kSignH / 2;
  p.layer(plate, ink, kSignOutline);
  p.roundedRect(cx - kSignW / 2, top, kSignW, kSignH, 9);
  p.layer(0, ink, 2.1f);
  p.text("Limit", cx, top + 10, 10.5f, 3.6f);
  const std::string digits = std::to_string(limit);
  const bool wide = digits.size() > 2;
  p.layer(0, ink, wide ? 3.2f : 4.4f);
  p.text(digits, cx, top + (wide ? 32.5f : 31), wide ? 16.0f : 20.0f, wide ? 4.8f : 7);
}

}  // namespace

Drawing draw(const Look& look) {
  ShapePainter p(look.size);
  const float out = std::clamp(look.signOut, 0.0f, 1.0f);
  const bool withSign = out > 0 && look.limit > 0;
  if (withSign) sign(p, look.limit, out * look.signOpacity, look.ring ? 0 : kSignAloneX);
  if (!look.ring) {
    if (!withSign) {  // something invisible: an empty drawing would leave the last one on screen
      p.layer(faded(kDisc, 0));
      p.circle(kCentreX, kCentreY, kRadius);
    }
    return p.finish();
  }
  p.layer(faded(kDisc, look.ringOpacity));
  p.circle(kCentreX, kCentreY, kRadius);
  p.layer(0, faded(kTrack, look.ringOpacity), kRingWidth);
  p.arc(kCentreX, kCentreY, kRingRadius, kRingRadius, kFrom, kFrom + kSweep);
  const float full = std::clamp(look.mph / kFullMph, 0.0f, 1.0f);
  if (full > 0.004f) {
    p.layer(0, faded(look.over ? look.overArgb : look.ringArgb, look.ringOpacity), kRingWidth);
    p.arc(kCentreX, kCentreY, kRingRadius, kRingRadius, kFrom, kFrom + kSweep * full);
  }
  return p.finish();
}

bool looksDifferent(const Look& a, const Look& b) {
  if (a.signOut != b.signOut || a.ring != b.ring || a.size != b.size) return true;
  if (b.signOut > 0 && a.signOpacity != b.signOpacity) return true;
  if (b.signOut > 0 && a.limit != b.limit) return true;
  if (!b.ring) return false;
  if (a.over != b.over || a.ringOpacity != b.ringOpacity) return true;
  if (a.ringArgb != b.ringArgb || a.overArgb != b.overArgb) return true;
  const float x = std::min(a.mph, kFullMph), y = std::min(b.mph, kFullMph);
  return std::abs(x - y) >= 0.25f || (y == 0) != (x == 0);
}

}  // namespace gauge

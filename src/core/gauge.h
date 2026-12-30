#pragma once
#include "core/shape_path.h"
#include "core/tuning.h"

// The speed ring and, to its left, the limit sign, in UI units at normal size, relative to the top left of a
// kWidth x kHeight box with the ring at its right end. Both are kHeight tall and never touch.
namespace gauge {

inline constexpr float kRadius = 33;      // the dark disc
inline constexpr float kSignWidth = 57;   // with its outline
inline constexpr float kGap = 6;          // between the two
inline constexpr float kWidth = kSignWidth + kGap + 2 * kRadius;
inline constexpr float kHeight = 2 * kRadius;
inline constexpr float kCentreX = kWidth - kRadius;
inline constexpr float kCentreY = kRadius;
// How far right the sign goes when it takes the ring's place.
inline constexpr float kSignAloneX = kWidth - kSignWidth;
inline constexpr float kFullMph = 120;  // the ring is full

// The text over it: font sizes (a point is one UI unit) and how far the middle of each line is
// from the ring's centre.
inline constexpr int kNumberPoints = 26;
inline constexpr int kWideNumberPoints = 21;  // three digits
inline constexpr int kUnitPoints = 13;
inline constexpr float kNumberRise = 4.5f;
inline constexpr float kUnitDrop = 14.5f;

struct Look {
  float mph = 0;  // how far the bar goes, whatever the units on screen
  int limit = 0;  // the number on the sign
  float signOut = 0;  // 0 not there, 1 fully there; in between it fades
  bool over = false;  // faster than the limit: the ring's bar turns pink
  float ringOpacity = 1;  // lower while a minimap icon is underneath
  float signOpacity = 1;
  bool ring = true;  // false: the sign alone, in the ring's place
  float size = 1;
  std::uint32_t ringArgb = kTeal, overArgb = kPink;

  bool operator==(const Look&) const = default;
};

Drawing draw(const Look& look);

// Whether going from `a` to `b` is worth repainting.
bool looksDifferent(const Look& a, const Look& b);

}  // namespace gauge

#pragma once
#include <cstdint>

inline constexpr std::uint32_t kTeal = 0xFF23E6CF, kPink = 0xFFFF5F98;

// Small preferences. The defaults change nothing.
struct Tuning {
  bool alwaysLimit = false;  // the sign stays out while the road has a limit
  int leeway = 0;            // how far over the limit the bar still keeps its normal colour
  float size = 1;            // of the ring, the sign and the text
  std::uint32_t ring = kTeal, over = kPink;  // the bar's colours, ARGB

  bool operator==(const Tuning&) const = default;
};

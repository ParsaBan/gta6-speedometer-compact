#pragma once
#include <cstdint>
#include <string>

enum class Units : std::uint8_t { mph, kmh };

// Metres per second -> the whole number to show (0..999). Creep below 0.14 m/s and
// anything that is not a finite number shows as 0.
int speedFromMps(float metresPerSecond, Units units);

// "mph" or "km/h"
const char* unitText(Units units);

// "57 mph"
std::string speedText(int speed, Units units);

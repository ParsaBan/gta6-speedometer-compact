#pragma once
#include <array>
#include <cstdint>
#include <span>

#include "core/cover.h"

// Where the minimap's icons are on screen now, in units from the top left of the minimap's frame.
// The game draws them into the map's picture, so there are no widgets to ask: this projects the
// icons' world positions through the map's own camera. Only reads game memory, guarded; anything
// unexpected gives no icons (the gauge then simply stays solid).
// The result stays valid until the next call. For the game's UI thread only.
std::span<const Icon> readMapIcons(std::uintptr_t base, std::uintptr_t minimap,
                                   std::array<float, 2> frame, std::uint64_t nowMs);

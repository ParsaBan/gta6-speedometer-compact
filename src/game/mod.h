#pragma once
#include "core/layout.h"
#include "core/speed.h"
#include "core/tuning.h"
#include "game/image.h"

enum class Style { ring, ringWithLimitSign };

// Installs the two minimap hooks. False (and nothing changed) if any address does not hold
// the expected code. The hooks stay until the game exits.
bool modStart(const ImageInfo& image, Style style, const Margins& margins);

// Takes the hooks out again, for a loader that asks its mods to stop.
void modStop();

// Safe from any thread, any time.
void modSetMargins(const Margins& margins);
void modSetShown(const Shown& shown);
void modSetUnits(Units units);
void modSetTuning(const Tuning& tuning);
void modSetRoundLimits(bool on);  // limits in km/h to the nearest ten
void modSetIconOpacity(float opacity);  // 0..1 over a minimap icon

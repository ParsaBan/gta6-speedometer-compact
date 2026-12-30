#pragma once
#include <filesystem>

#include "core/layout.h"
#include "core/speed.h"
#include "core/tuning.h"

// Writes the commented default ini if there is none. One from an older version gets the settings
// it is missing; what is already there is never changed.
void writeDefaultConfig(const std::filesystem::path& ini);
// Missing or unreadable values come back as the defaults.
Margins loadConfig(const std::filesystem::path& ini);
// Which parts are on; both unless switched off.
Shown loadShown(const std::filesystem::path& ini);
// mph unless Units says kmh.
Units loadUnits(const std::filesystem::path& ini);
// Off unless RoundLimits is on.
bool loadRoundLimits(const std::filesystem::path& ini);
// The rest, each at its default when missing or unreadable.
Tuning loadTuning(const std::filesystem::path& ini);
// IconOpacity as 0..1: how solid the speedometer is over a minimap icon. 1 (never
// see-through) when FadeOverIcons is 0.
float loadIconOpacity(const std::filesystem::path& ini);

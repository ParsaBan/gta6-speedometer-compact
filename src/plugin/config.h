#pragma once
#include <filesystem>

#include "core/layout.h"

// Writes the commented default ini if there is none. Never overwrites.
void writeDefaultConfig(const std::filesystem::path& ini);
// Missing or unreadable values come back as the defaults.
Margins loadConfig(const std::filesystem::path& ini);
// Which parts are on; both unless switched off.
Shown loadShown(const std::filesystem::path& ini);
// IconOpacity as 0..1: how solid the speedometer is over a minimap icon. 1 (never
// see-through) when FadeOverIcons is 0.
float loadIconOpacity(const std::filesystem::path& ini);

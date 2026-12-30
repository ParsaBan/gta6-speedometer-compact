#include "plugin/config.h"

#include <windows.h>

#include <algorithm>
#include <fstream>
#include <system_error>

void writeDefaultConfig(const std::filesystem::path& ini) {
  std::error_code ec;
  if (std::filesystem::exists(ini, ec) || ec) return;
  std::filesystem::create_directories(ini.parent_path(), ec);
  std::ofstream f(ini, std::ios::binary);
  f << "; Speedometer position, in the game's own UI units (0 to 4000).\r\n"
       "; -1 is the normal place. Saving this file moves the speedometer while you play.\r\n"
       "[Speedometer]\r\n"
       "; 1 = show, 0 = hide. The speed limit sign takes the speedometer's place when it is alone.\r\n"
       "ShowSpeedometer=1\r\n"
       "ShowSpeedLimit=1\r\n"
       "; Distance from the right edge of the minimap.\r\n"
       "MarginRight=-1\r\n"
       "; Distance from the bottom edge of the minimap.\r\n"
       "MarginBottom=-1\r\n"
       "; 1 = turn see-through over icons on the minimap, 0 = always solid.\r\n"
       "FadeOverIcons=1\r\n"
       "; How solid the ring or the sign stays while it covers an icon on the minimap, in\r\n"
       "; percent, from 0 (invisible) to 100 (solid). Only used with FadeOverIcons=1.\r\n"
       "IconOpacity=35\r\n";
}

Margins loadConfig(const std::filesystem::path& ini) {
  auto get = [&](const wchar_t* key) {
    const int v = static_cast<int>(GetPrivateProfileIntW(L"Speedometer", key, -1, ini.c_str()));
    return std::clamp(v, -1, 4000);
  };
  return {get(L"MarginRight"), get(L"MarginBottom")};
}

Shown loadShown(const std::filesystem::path& ini) {
  auto on = [&](const wchar_t* key) {
    return GetPrivateProfileIntW(L"Speedometer", key, 1, ini.c_str()) != 0;
  };
  return {on(L"ShowSpeedometer"), on(L"ShowSpeedLimit")};
}

float loadIconOpacity(const std::filesystem::path& ini) {
  if (GetPrivateProfileIntW(L"Speedometer", L"FadeOverIcons", 1, ini.c_str()) == 0) return 1;
  const int v = static_cast<int>(GetPrivateProfileIntW(L"Speedometer", L"IconOpacity", 35, ini.c_str()));
  return static_cast<float>(std::clamp(v, 0, 100)) / 100;
}

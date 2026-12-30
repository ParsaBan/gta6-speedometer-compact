#include "plugin/config.h"

#include <windows.h>

#include <algorithm>
#include <cwchar>
#include <cwctype>
#include <fstream>
#include <string>
#include <system_error>
#include <utility>

namespace {

std::wstring read(const std::filesystem::path& ini, const wchar_t* key) {
  wchar_t b[32]{};
  GetPrivateProfileStringW(L"Speedometer", key, L"", b, static_cast<DWORD>(std::size(b)), ini.c_str());
  return b;
}

void addMissing(const std::filesystem::path& ini) {
  constexpr std::pair<const wchar_t*, const wchar_t*> kNew[]{
      {L"ShowSpeedometer", L"1"}, {L"ShowSpeedLimit", L"1"}, {L"Units", L"mph"}, {L"RoundLimits", L"0"},
      {L"AlwaysShowLimit", L"0"}, {L"LimitLeeway", L"0"}, {L"Size", L"100"},
      {L"RingColor", L"23E6CF"}, {L"OverColor", L"FF5F98"}};
  for (const auto& [key, value] : kNew)
    if (read(ini, key).empty()) WritePrivateProfileStringW(L"Speedometer", key, value, ini.c_str());
}

// Six hex digits, as in 23E6CF, with or without a #.
std::uint32_t readColour(const std::filesystem::path& ini, const wchar_t* key, std::uint32_t normal) {
  std::wstring v = read(ini, key);
  if (v.starts_with(L'#')) v.erase(0, 1);
  if (v.size() != 6 || !std::ranges::all_of(v, [](wchar_t c) { return std::iswxdigit(c) != 0; })) return normal;
  return 0xFF000000 | std::wcstoul(v.c_str(), nullptr, 16);
}

}  // namespace

void writeDefaultConfig(const std::filesystem::path& ini) {
  std::error_code ec;
  const bool exists = std::filesystem::exists(ini, ec);
  if (ec) return;
  if (exists) return addMissing(ini);
  std::filesystem::create_directories(ini.parent_path(), ec);
  std::ofstream f(ini, std::ios::binary);
  f << "; Speedometer position, in the game's own UI units (0 to 4000).\r\n"
       "; -1 is the normal place. Saving this file moves the speedometer while you play.\r\n"
       "[Speedometer]\r\n"
       "; 1 = show, 0 = hide. The speed limit sign takes the speedometer's place when it is alone.\r\n"
       "ShowSpeedometer=1\r\n"
       "ShowSpeedLimit=1\r\n"
       "; mph or kmh, for the speed and the limit.\r\n"
       "Units=mph\r\n"
       "; 1 = limits in km/h to the nearest 10 (110 instead of 113), 0 = exact.\r\n"
       "RoundLimits=0\r\n"
       "; 1 = keep the sign up whenever the road has a limit, 0 = only near the limit or over it.\r\n"
       "AlwaysShowLimit=0\r\n"
       "; How far over the limit you can go before the ring changes colour, 0 to 50.\r\n"
       "LimitLeeway=0\r\n"
       "; Size in percent, 50 to 200.\r\n"
       "Size=100\r\n"
       "; The ring's colour, and the one over the limit, as RRGGBB.\r\n"
       "RingColor=23E6CF\r\n"
       "OverColor=FF5F98\r\n"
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

Units loadUnits(const std::filesystem::path& ini) {
  const std::wstring v = read(ini, L"Units");
  for (const wchar_t* name : {L"kmh", L"km/h", L"kph"})
    if (_wcsicmp(v.c_str(), name) == 0) return Units::kmh;
  return Units::mph;
}

bool loadRoundLimits(const std::filesystem::path& ini) {
  return GetPrivateProfileIntW(L"Speedometer", L"RoundLimits", 0, ini.c_str()) != 0;
}

Tuning loadTuning(const std::filesystem::path& ini) {
  auto number = [&](const wchar_t* key, int normal, int least, int most) {
    const int v = static_cast<int>(GetPrivateProfileIntW(L"Speedometer", key, normal, ini.c_str()));
    return std::clamp(v, least, most);
  };
  return {.alwaysLimit = number(L"AlwaysShowLimit", 0, 0, 1) != 0,
          .leeway = number(L"LimitLeeway", 0, 0, 50),
          .size = static_cast<float>(number(L"Size", 100, 50, 200)) / 100,
          .ring = readColour(ini, L"RingColor", kTeal),
          .over = readColour(ini, L"OverColor", kPink)};
}

float loadIconOpacity(const std::filesystem::path& ini) {
  if (GetPrivateProfileIntW(L"Speedometer", L"FadeOverIcons", 1, ini.c_str()) == 0) return 1;
  const int v = static_cast<int>(GetPrivateProfileIntW(L"Speedometer", L"IconOpacity", 35, ini.c_str()));
  return static_cast<float>(std::clamp(v, 0, 100)) / 100;
}

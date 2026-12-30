#include <gtest/gtest.h>
#include <windows.h>

#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>

#include "plugin/config.h"

namespace {
struct TempDir {
  std::filesystem::path dir = std::filesystem::temp_directory_path() /
                              ("sp_cfg_" + std::to_string(GetCurrentProcessId()));
  ~TempDir() {
    std::error_code ec;
    std::filesystem::remove_all(dir, ec);
  }
};
}  // namespace

TEST(Config, DefaultFileKeepsGameDistances) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_EQ(loadConfig(ini), (Margins{-1, -1}));  // no file yet
  writeDefaultConfig(ini);
  ASSERT_TRUE(std::filesystem::exists(ini));
  EXPECT_EQ(loadConfig(ini), (Margins{-1, -1}));
}

TEST(Config, ReadsClampsAndNeverOverwrites) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  std::filesystem::create_directories(t.dir);
  std::ofstream(ini) << "[Speedometer]\nMarginRight=40\nMarginBottom=99999\n";
  writeDefaultConfig(ini);
  EXPECT_EQ(loadConfig(ini), (Margins{40, 4000}));
}

TEST(Config, IconOpacityDefaultsAndClamps) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_FLOAT_EQ(loadIconOpacity(ini), 0.35f);
  writeDefaultConfig(ini);
  EXPECT_FLOAT_EQ(loadIconOpacity(ini), 0.35f);
  std::ofstream(ini) << "[Speedometer]\nIconOpacity=250\n";
  EXPECT_EQ(loadIconOpacity(ini), 1);
  std::ofstream(ini) << "[Speedometer]\nIconOpacity=-5\n";
  EXPECT_EQ(loadIconOpacity(ini), 0);
  std::ofstream(ini) << "[Speedometer]\nFadeOverIcons=0\nIconOpacity=20\n";
  EXPECT_EQ(loadIconOpacity(ini), 1);  // switched off
  std::ofstream(ini) << "[Speedometer]\nFadeOverIcons=1\nIconOpacity=20\n";
  EXPECT_FLOAT_EQ(loadIconOpacity(ini), 0.2f);
}

TEST(Config, EachPartCanBeSwitchedOff) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_EQ(loadShown(ini), (Shown{true, true}));
  writeDefaultConfig(ini);
  EXPECT_EQ(loadShown(ini), (Shown{true, true}));
  std::ofstream(ini) << "[Speedometer]\nMarginRight=40\n";  // from an older version
  EXPECT_EQ(loadShown(ini), (Shown{true, true}));
  std::ofstream(ini) << "[Speedometer]\nShowSpeedometer=0\n";
  EXPECT_EQ(loadShown(ini), (Shown{false, true}));
  std::ofstream(ini) << "[Speedometer]\nShowSpeedLimit=0\n";
  EXPECT_EQ(loadShown(ini), (Shown{true, false}));
}

TEST(Config, UnitsAreMphUnlessTheFileSaysKmh) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_EQ(loadUnits(ini), Units::mph);
  writeDefaultConfig(ini);
  EXPECT_EQ(loadUnits(ini), Units::mph);
  for (const char* v : {"kmh", "KMH", "km/h", " kph "}) {
    std::ofstream(ini) << "[Speedometer]\nUnits=" << v << "\n";
    EXPECT_EQ(loadUnits(ini), Units::kmh) << v;
  }
  for (const char* v : {"mph", "", "knots"}) {
    std::ofstream(ini) << "[Speedometer]\nUnits=" << v << "\n";
    EXPECT_EQ(loadUnits(ini), Units::mph) << v;
  }
}

TEST(Config, AnOlderFileGetsTheNewSettingsAndKeepsItsOwn) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  std::filesystem::create_directories(t.dir);
  std::ofstream(ini) << "; mine\n[Speedometer]\nMarginRight=40\nShowSpeedLimit=0\nIconOpacity=20\n";
  writeDefaultConfig(ini);
  writeDefaultConfig(ini);  // the next start changes nothing more
  std::ifstream f(ini);
  const std::string s{std::istreambuf_iterator<char>(f), {}};
  EXPECT_NE(s.find("; mine"), std::string::npos);
  for (const char* line : {"MarginRight=40", "ShowSpeedLimit=0", "IconOpacity=20", "ShowSpeedometer=1", "Units=mph", "RoundLimits=0"}) {
    const auto at = s.find(line);
    EXPECT_NE(at, std::string::npos) << line;
    EXPECT_EQ(s.find(line, at + 1), std::string::npos) << line;
  }
  EXPECT_EQ(loadConfig(ini), (Margins{40, -1}));
  EXPECT_EQ(loadShown(ini), (Shown{true, false}));
}

TEST(Config, LimitsAreOnlyRoundedWhenAsked) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_FALSE(loadRoundLimits(ini));
  writeDefaultConfig(ini);
  EXPECT_FALSE(loadRoundLimits(ini));
  std::ofstream(ini) << "[Speedometer]\nUnits=kmh\n";
  writeDefaultConfig(ini);
  EXPECT_FALSE(loadRoundLimits(ini));
  EXPECT_EQ(loadUnits(ini), Units::kmh);
  std::ofstream(ini) << "[Speedometer]\nRoundLimits=1\n";
  EXPECT_TRUE(loadRoundLimits(ini));
}

TEST(Config, TuningDefaultsClampsAndReadsColours) {
  TempDir t;
  const auto ini = t.dir / "Speedometer.ini";
  EXPECT_EQ(loadTuning(ini), Tuning{});
  writeDefaultConfig(ini);
  EXPECT_EQ(loadTuning(ini), Tuning{});  // the file spells out the same defaults
  std::ofstream(ini) << "[Speedometer]\nUnits=kmh\n";
  writeDefaultConfig(ini);
  EXPECT_EQ(loadTuning(ini), Tuning{});
  std::ofstream(ini) << "[Speedometer]\nAlwaysShowLimit=1\nLimitLeeway=5\nSize=150\nRingColor=#4aa8ff\nOverColor=FF9F2E\n";
  EXPECT_EQ(loadTuning(ini), (Tuning{true, 5, 1.5f, 0xFF4AA8FF, 0xFFFF9F2E}));
  std::ofstream(ini) << "[Speedometer]\nLimitLeeway=-3\nSize=9000\nRingColor=blue\nOverColor=12345\n";
  EXPECT_EQ(loadTuning(ini), (Tuning{false, 0, 2.0f, kTeal, kPink}));
  std::ofstream(ini) << "[Speedometer]\nLimitLeeway=900\nSize=1\n";
  EXPECT_EQ(loadTuning(ini), (Tuning{false, 50, 0.5f, kTeal, kPink}));
}

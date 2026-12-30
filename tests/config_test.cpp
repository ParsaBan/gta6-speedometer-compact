#include <gtest/gtest.h>
#include <windows.h>

#include <filesystem>
#include <fstream>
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

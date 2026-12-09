#include <firelight/settings/settings_catalog.hpp>

#include <gtest/gtest.h>
#include <libretro/platform_cores.hpp>
#include <set>
#include <string>
#include <vector>

// Checks the catalog JSON that ships in data/settings against what the app reads
namespace firelight::settings {

TEST(ShippedSettingsCatalogTest, ParsesAndValidatesCleanly) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR)) << "could not read " << FL_SETTINGS_CATALOG_DIR;

  for (const auto &problem : c.validate()) {
    ADD_FAILURE() << "settings catalog: " << problem;
  }

  EXPECT_FALSE(c.pages().empty());
  EXPECT_FALSE(c.groups().empty());
  EXPECT_FALSE(c.commonSettings().empty());

  for (const auto &group : c.groups()) {
    EXPECT_FALSE(group.label.empty()) << "group '" << group.id << "' has no label";
  }

  for (const auto *setting : c.allSettings()) {
    EXPECT_FALSE(setting->label.empty()) << "setting '" << setting->key << "' has no label";
  }
}

// EmulatorInstance falls back to these defaults when no tier stores a value, so
// a missing key would leave the emulator with an empty picture mode
TEST(ShippedSettingsCatalogTest, DeclaresTheCommonKeysEmulatorInstanceReads) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const std::vector<std::pair<std::string, std::string>> expected = {{"picture-mode", "aspect-ratio-fill"},
                                                                     {"aspect-ratio", "emulator-corrected"},
                                                                     {"integer-scale", "0"},
                                                                     {"rewind-enabled", "true"}};

  for (const auto &[key, defaultValue] : expected) {
    const auto *setting = c.findByKey(key);
    ASSERT_NE(setting, nullptr) << "EmulatorInstance reads '" << key << "', which the catalog doesn't declare";
    EXPECT_FALSE(c.isAppSetting(key)) << "'" << key << "' must cascade game -> platform -> global";
    EXPECT_EQ(c.defaultForCommonKey(key), defaultValue) << "'" << key << "' is not a common setting with that default";
  }

  EXPECT_EQ(c.findByKey("rewind-enabled")->type, SettingType::BOOLEAN);
}

// 0 means "the largest scale that fits", which the renderer relies on
TEST(ShippedSettingsCatalogTest, IntegerScaleOffersAutoAsTheDefault) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const auto *setting = c.findByKey("integer-scale");
  ASSERT_NE(setting, nullptr);
  EXPECT_EQ(setting->type, SettingType::OPTIONS);
  EXPECT_EQ(setting->defaultValue, "0");
  ASSERT_FALSE(setting->options.empty());
  EXPECT_EQ(setting->options.front().value, "0");
  EXPECT_EQ(setting->options.front().label, "Auto");

  for (const auto &option : setting->options) {
    EXPECT_NO_THROW((void)std::stoi(option.value)) << "EmulatorInstance parses '" << option.value << "' as a number";
  }
}

// The catalog files core settings under the core's library name. A name no
// platform runs would never be shown or applied
TEST(ShippedSettingsCatalogTest, EveryCoreItConfiguresIsOneAPlatformRuns) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  std::set<std::string> coresInUse;
  for (int platformId = 0; platformId <= 64; ++platformId) {
    if (const auto core = libretro::coreNameForPlatform(platformId); !core.empty()) {
      coresInUse.insert(core);
    }
  }

  for (const auto &[coreName, settings] : c.allCoreSettings()) {
    EXPECT_TRUE(coresInUse.contains(coreName)) << "the catalog has settings for '" << coreName
                                               << "', which no platform runs";
  }
}

} // namespace firelight::settings

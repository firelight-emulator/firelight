#include "app/audio/audio_settings.hpp"

#include <firelight/settings/settings_catalog.hpp>

#include <gtest/gtest.h>
#include <string>

namespace firelight::settings {

TEST(ShippedSettingsCatalogTest, DeclaresTheAudioOutputKeyAudioManagerReads) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const auto *setting = c.findByKey(audio::OUTPUT_DEVICE_KEY);
  ASSERT_NE(setting, nullptr);
  EXPECT_TRUE(c.isAppSetting(audio::OUTPUT_DEVICE_KEY));
  EXPECT_TRUE(setting->audioDeviceSource);
  EXPECT_TRUE(setting->options.empty());
  EXPECT_TRUE(setting->defaultValue.empty());
}

TEST(ShippedSettingsCatalogTest, DeclaresTheMuteKeyAudioManagerReads) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const auto *setting = c.findByKey(audio::MUTED_KEY);
  ASSERT_NE(setting, nullptr);
  EXPECT_TRUE(c.isAppSetting(audio::MUTED_KEY));
  EXPECT_EQ(setting->type, SettingType::BOOLEAN);
  EXPECT_EQ(setting->defaultValue, "false");
}

TEST(ShippedSettingsCatalogTest, DeclaresTheVolumeKeyAudioManagerReads) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const auto *setting = c.findByKey(audio::VOLUME_KEY);
  ASSERT_NE(setting, nullptr);
  EXPECT_TRUE(c.isAppSetting(audio::VOLUME_KEY));
  EXPECT_EQ(setting->type, SettingType::INTEGER);
  EXPECT_EQ(setting->widget, "slider");
  EXPECT_EQ(setting->minValue, 0);
  EXPECT_EQ(setting->maxValue, 100);
  EXPECT_EQ(setting->defaultValue, "100");
}

TEST(ShippedSettingsCatalogTest, DeclaresTheLatencyKeyAudioManagerReads) {
  SettingsCatalog c;
  ASSERT_TRUE(c.loadFromDirectory(FL_SETTINGS_CATALOG_DIR));

  const auto *setting = c.findByKey(audio::LATENCY_KEY);
  ASSERT_NE(setting, nullptr);
  EXPECT_FALSE(c.isAppSetting(audio::LATENCY_KEY));
  EXPECT_EQ(setting->minValue, audio::MIN_LATENCY_MS);
  EXPECT_EQ(setting->maxValue, audio::MAX_LATENCY_MS);
  EXPECT_EQ(setting->defaultValue, std::to_string(audio::DEFAULT_LATENCY_MS));
}

} // namespace firelight::settings

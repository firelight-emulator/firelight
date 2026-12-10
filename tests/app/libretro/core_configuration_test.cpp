#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>
#include <libretro/core_configuration.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::settings {

class CoreConfigurationTest : public testing::Test {
protected:
  static constexpr auto CONTENT_HASH = "abc123";
  static constexpr auto KEY = "gambatte_gb_colorization";

  SqliteSettingsRepository m_repository{":memory:"};
  SettingsService m_settings{m_repository};
  CoreConfiguration m_config{
      CONTENT_HASH,
      *platforms::getPlatform(platforms::PLATFORM_ID_GAMEBOY), m_settings};
};

TEST_F(CoreConfigurationTest, UsesTheGameValueOverThePlatformValue) {
  m_settings.setPlatformValue(platforms::PLATFORM_ID_GAMEBOY, KEY, "disabled");
  m_settings.setGameValue(CONTENT_HASH, KEY, "internal");

  EXPECT_EQ("internal", m_config.getOptionValue(KEY));
}

TEST_F(CoreConfigurationTest, UsesThePlatformValueWhenTheGameHasNone) {
  m_settings.setPlatformValue(platforms::PLATFORM_ID_GAMEBOY, KEY, "disabled");

  EXPECT_EQ("disabled", m_config.getOptionValue(KEY));
}

TEST_F(CoreConfigurationTest, UsesTheFirelightDefaultWhenNothingIsStored) {
  EXPECT_EQ("auto", m_config.getOptionValue(KEY));
}

} // namespace firelight::settings

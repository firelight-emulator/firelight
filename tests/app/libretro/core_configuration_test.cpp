#include <firelight/platforms/platform_id.hpp>
#include <firelight/settings/settings_catalog.hpp>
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
  CoreConfiguration m_config{CONTENT_HASH, platforms::PLATFORM_ID_GAMEBOY,
                             SettingsCatalog::instance().settingsForCore("gambatte_libretro"),
                             SettingsCatalog::instance().coreDefaults("gambatte_libretro"), m_settings};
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

TEST(CoreConfigurationMappingTest, AFriendlySettingDrivesItsCoreOption) {
  SqliteSettingsRepository repository{":memory:"};
  SettingsService service{repository};
  CoreConfiguration config{"abc123", platforms::PLATFORM_ID_GAMEBOY_ADVANCE,
                           SettingsCatalog::instance().settingsForCore("mgba_libretro"),
                           SettingsCatalog::instance().coreDefaults("mgba_libretro"), service};

  service.setGameValue("abc123", "gba-color-correction", "GBA");

  EXPECT_EQ("GBA", config.getOptionValue("mgba_color_correction"));
}

// The display offers OpenGL, so N64 uses GLideN64 rather than the core's Vulkan renderer
TEST(CoreConfigurationMappingTest, N64UsesTheOpenGLRendererByDefault) {
  SqliteSettingsRepository repository{":memory:"};
  SettingsService service{repository};
  CoreConfiguration config{"abc123", platforms::PLATFORM_ID_N64,
                           SettingsCatalog::instance().settingsForCore("mupen64plus_next_libretro"),
                           SettingsCatalog::instance().coreDefaults("mupen64plus_next_libretro"), service};

  EXPECT_EQ("gliden64", config.getOptionValue("mupen64plus-rdp-plugin"));
}

} // namespace firelight::settings

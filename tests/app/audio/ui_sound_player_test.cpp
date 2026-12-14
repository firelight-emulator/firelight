#include "app/audio/ui_sound_player.hpp"

#include "app/audio/audio_settings.hpp"

#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <QTest>
#include <gtest/gtest.h>

namespace firelight::audio {

class UiSoundPlayerTest : public testing::Test {
protected:
  settings::SqliteSettingsRepository m_repo{":memory:"};
  settings::SettingsService m_service{m_repo};
  UiSoundPlayer m_player{m_service};
};

TEST_F(UiSoundPlayerTest, ANewPlayerHasNoStream) { EXPECT_FALSE(m_player.isRunning()); }

TEST_F(UiSoundPlayerTest, ChoosingAnOutputBeforeStartOpensNoStream) {
  m_service.setGlobalValue(OUTPUT_DEVICE_KEY, "No such output");

  // Longer than the player waits before it reopens after the output changes
  QTest::qWait(500);

  EXPECT_FALSE(m_player.isRunning());
}

} // namespace firelight::audio

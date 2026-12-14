#include "app/audio/ui_sound_player.hpp"

#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::audio {

class UiSoundArbitrationTest : public testing::Test {
protected:
  settings::SqliteSettingsRepository m_repo{":memory:"};
  settings::SettingsService m_service{m_repo};
  UiSoundPlayer m_player{m_service};

  bool ask() { return m_player.request(0, 1.0, 1); }
};

TEST_F(UiSoundArbitrationTest, ASoundOutsideAnInputIsNotHeard) { EXPECT_FALSE(ask()); }

TEST_F(UiSoundArbitrationTest, TheFirstRequestInAnInputIsHeard) {
  UiSoundPlayer::GuiInputScope scope(&m_player);

  EXPECT_TRUE(ask());
}

TEST_F(UiSoundArbitrationTest, LaterRequestsInTheSameInputAreNotHeard) {
  UiSoundPlayer::GuiInputScope scope(&m_player);
  ASSERT_TRUE(ask());

  EXPECT_FALSE(ask());
  EXPECT_FALSE(ask());
}

TEST_F(UiSoundArbitrationTest, EachInputIsHeardOnce) {
  for (auto i = 0; i < 3; ++i) {
    UiSoundPlayer::GuiInputScope scope(&m_player);

    EXPECT_TRUE(ask());
    EXPECT_FALSE(ask());
  }
}

TEST_F(UiSoundArbitrationTest, ClaimingTakesTheInputsSound) {
  UiSoundPlayer::GuiInputScope scope(&m_player);
  m_player.claim();

  EXPECT_FALSE(ask());
}

TEST_F(UiSoundArbitrationTest, ClaimingOutsideAnInputDoesNotCarryOver) {
  m_player.claim();

  UiSoundPlayer::GuiInputScope scope(&m_player);

  EXPECT_TRUE(ask());
}

TEST_F(UiSoundArbitrationTest, ANestedInputArbitratesSeparately) {
  UiSoundPlayer::GuiInputScope outer(&m_player);
  ASSERT_TRUE(ask());

  {
    UiSoundPlayer::GuiInputScope inner(&m_player);
    EXPECT_TRUE(ask());
  }

  EXPECT_FALSE(ask());
}

TEST_F(UiSoundArbitrationTest, AnExemptSoundDoesNotSpendTheInput) {
  UiSoundPlayer::GuiInputScope scope(&m_player);
  m_player.play(0, 1.0, 1);

  EXPECT_TRUE(ask());
}

TEST_F(UiSoundArbitrationTest, AnExemptSoundSurvivesAClaim) {
  UiSoundPlayer::GuiInputScope scope(&m_player);
  m_player.claim();
  m_player.play(0, 1.0, 1);

  EXPECT_FALSE(ask());
}

TEST_F(UiSoundArbitrationTest, AnInputThatSaidNothingDoesNotSpendTheNext) {
  {
    UiSoundPlayer::GuiInputScope quiet(&m_player);
  }

  UiSoundPlayer::GuiInputScope scope(&m_player);

  EXPECT_TRUE(ask());
}

} // namespace firelight::audio

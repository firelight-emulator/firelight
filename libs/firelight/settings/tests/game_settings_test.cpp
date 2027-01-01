#include <firelight/settings/game_settings.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>

namespace firelight::settings {
namespace {

constexpr auto CATALOG = R"JSON(
{
  "common": [
    {"key": "speed", "label": "Speed", "type": "string", "default": "default"}
  ]
}
)JSON";

class GameSettingsTest : public testing::Test {
protected:
  void SetUp() override { ASSERT_TRUE(SettingsCatalog::instance().loadFromJson(CATALOG)); }
  void TearDown() override { SettingsCatalog::instance().loadFromJson("{}"); }

  SqliteSettingsRepository m_repository{":memory:"};
  SettingsService m_service{m_repository};
  GameSettings m_game = m_service.forGame("hash", 3);
};

TEST_F(GameSettingsTest, UsesTheCatalogDefaultWhenNothingIsSaved) {
  EXPECT_EQ(m_game.getValue("speed"), "default");
  EXPECT_EQ(m_game.getValue("unknown"), "");
}

TEST_F(GameSettingsTest, EachCloserTierWinsAsItIsSet) {
  m_service.setGlobalValue("speed", "global");
  EXPECT_EQ(m_game.getValue("speed"), "global");

  m_service.setPlatformValue(3, "speed", "platform");
  EXPECT_EQ(m_game.getValue("speed"), "platform");

  m_service.setGameValue("hash", "speed", "game");
  EXPECT_EQ(m_game.getValue("speed"), "game");

  m_service.setSessionOverride("speed", "session");
  EXPECT_EQ(m_game.getValue("speed"), "session");
}

TEST_F(GameSettingsTest, AResetFallsBackToTheNextTier) {
  m_service.setGlobalValue("speed", "global");
  m_service.setGameValue("hash", "speed", "game");

  m_service.resetGameValue("hash", "speed");

  EXPECT_EQ(m_game.getValue("speed"), "global");
}

TEST_F(GameSettingsTest, IgnoresOtherGamesAndPlatforms) {
  m_service.setGameValue("other", "speed", "game");
  m_service.setPlatformValue(4, "speed", "platform");

  EXPECT_EQ(m_game.getValue("speed"), "default");
}

} // namespace
} // namespace firelight::settings

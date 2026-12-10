#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <filesystem>
#include <gtest/gtest.h>

namespace firelight::settings {

class SettingsServiceTest : public testing::Test {
protected:
  std::unique_ptr<SqliteSettingsRepository> m_repository;
  std::unique_ptr<SettingsService> m_service;

  ScopedConnection m_platformSettingChangedHandler;
  ScopedConnection m_platformSettingResetHandler;
  ScopedConnection m_gameSettingChangedHandler;
  ScopedConnection m_gameSettingResetHandler;
  ScopedConnection m_controllerSettingChangedHandler;
  ScopedConnection m_controllerSettingResetHandler;

  std::vector<PlatformSettingChangedEvent> m_platformSettingChangedEvents;
  std::vector<PlatformSettingResetEvent> m_platformSettingResetEvents;
  std::vector<GameSettingChangedEvent> m_gameSettingChangedEvents;
  std::vector<GameSettingResetEvent> m_gameSettingResetEvents;
  std::vector<ControllerSettingChangedEvent> m_controllerSettingChangedEvents;
  std::vector<ControllerSettingResetEvent> m_controllerSettingResetEvents;

  void SetUp() override {
    m_repository = std::make_unique<SqliteSettingsRepository>(":memory:");
    m_service = std::make_unique<SettingsService>(*m_repository);

    // Subscribe to all events
    m_platformSettingChangedHandler = EventDispatcher::instance().subscribe<PlatformSettingChangedEvent>(
        [this](const PlatformSettingChangedEvent &event) { m_platformSettingChangedEvents.push_back(event); });

    m_platformSettingResetHandler = EventDispatcher::instance().subscribe<PlatformSettingResetEvent>(
        [this](const PlatformSettingResetEvent &event) { m_platformSettingResetEvents.push_back(event); });

    m_gameSettingChangedHandler = EventDispatcher::instance().subscribe<GameSettingChangedEvent>(
        [this](const GameSettingChangedEvent &event) { m_gameSettingChangedEvents.push_back(event); });

    m_gameSettingResetHandler = EventDispatcher::instance().subscribe<GameSettingResetEvent>(
        [this](const GameSettingResetEvent &event) { m_gameSettingResetEvents.push_back(event); });

    m_controllerSettingChangedHandler = EventDispatcher::instance().subscribe<ControllerSettingChangedEvent>(
        [this](const ControllerSettingChangedEvent &event) { m_controllerSettingChangedEvents.push_back(event); });

    m_controllerSettingResetHandler = EventDispatcher::instance().subscribe<ControllerSettingResetEvent>(
        [this](const ControllerSettingResetEvent &event) { m_controllerSettingResetEvents.push_back(event); });
  }

  void TearDown() override {
    m_service.reset();
    m_repository.reset();

    m_platformSettingChangedEvents.clear();
    m_platformSettingResetEvents.clear();
    m_gameSettingChangedEvents.clear();
    m_gameSettingResetEvents.clear();
    m_controllerSettingChangedEvents.clear();
    m_controllerSettingResetEvents.clear();
  }
};

//****************
// Platform values
//****************

TEST_F(SettingsServiceTest, GetPlatformValue_NonExistentReturnsNullopt) {
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";

  const auto value = m_service->getPlatformValue(PLATFORM_ID, key);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SettingsServiceTest, SetPlatformValue_Success_PublishesEvent) {
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  const bool success = m_service->setPlatformValue(PLATFORM_ID, key, value);

  EXPECT_TRUE(success);

  const auto retrievedValue = m_service->getPlatformValue(PLATFORM_ID, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(m_platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_platformSettingChangedEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_platformSettingChangedEvents[0].value, value);
}

TEST_F(SettingsServiceTest, SetPlatformValue_Update_PublishesNewEvent) {
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string initialValue = "initial_value";
  const std::string updatedValue = "updated_value";

  m_service->setPlatformValue(PLATFORM_ID, key, initialValue);
  m_service->setPlatformValue(PLATFORM_ID, key, updatedValue);

  ASSERT_EQ(m_platformSettingChangedEvents.size(), 2);
  EXPECT_EQ(m_platformSettingChangedEvents[0].value, initialValue);
  EXPECT_EQ(m_platformSettingChangedEvents[1].value, updatedValue);
}

TEST_F(SettingsServiceTest, ResetPlatformValue_Success_PublishesEvent) {
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setPlatformValue(PLATFORM_ID, key, value);
  const bool resetSuccess = m_service->resetPlatformValue(PLATFORM_ID, key);

  EXPECT_TRUE(resetSuccess);
  EXPECT_FALSE(m_service->getPlatformValue(PLATFORM_ID, key).has_value());

  ASSERT_EQ(m_platformSettingChangedEvents.size(), 1);
  ASSERT_EQ(m_platformSettingResetEvents.size(), 1);
  EXPECT_EQ(m_platformSettingResetEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, ResetPlatformValue_NonExistent_PublishesEvent) {
  constexpr int PLATFORM_ID = 1;
  const std::string key = "non_existent_key";

  const bool resetSuccess = m_service->resetPlatformValue(PLATFORM_ID, key);

  EXPECT_TRUE(resetSuccess);

  ASSERT_EQ(m_platformSettingResetEvents.size(), 1);
  EXPECT_EQ(m_platformSettingResetEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingResetEvents[0].key, key);
}

//****************
// Game values
//****************

TEST_F(SettingsServiceTest, GetGameValue_NonExistentReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";

  const auto value = m_service->getGameValue(contentHash, key);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SettingsServiceTest, SetGameValue_Success_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string value = "test_value";

  const bool success = m_service->setGameValue(contentHash, key, value);

  EXPECT_TRUE(success);

  const auto retrievedValue = m_service->getGameValue(contentHash, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(m_gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_gameSettingChangedEvents[0].value, value);
}

TEST_F(SettingsServiceTest, SetGameValue_Update_PublishesNewEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string initialValue = "initial_value";
  const std::string updatedValue = "updated_value";

  m_service->setGameValue(contentHash, key, initialValue);
  m_service->setGameValue(contentHash, key, updatedValue);

  ASSERT_EQ(m_gameSettingChangedEvents.size(), 2);
  EXPECT_EQ(m_gameSettingChangedEvents[0].value, initialValue);
  EXPECT_EQ(m_gameSettingChangedEvents[1].value, updatedValue);
}

TEST_F(SettingsServiceTest, ResetGameValue_Success_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setGameValue(contentHash, key, value);
  const bool resetSuccess = m_service->resetGameValue(contentHash, key);

  EXPECT_TRUE(resetSuccess);
  EXPECT_FALSE(m_service->getGameValue(contentHash, key).has_value());

  ASSERT_EQ(m_gameSettingChangedEvents.size(), 1);
  ASSERT_EQ(m_gameSettingResetEvents.size(), 1);
  EXPECT_EQ(m_gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, ResetGameValue_NonExistent_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "non_existent_key";

  const bool resetSuccess = m_service->resetGameValue(contentHash, key);

  EXPECT_TRUE(resetSuccess);

  ASSERT_EQ(m_gameSettingResetEvents.size(), 1);
  EXPECT_EQ(m_gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingResetEvents[0].key, key);
}

//********************************
// "Integration" tests
//********************************

TEST_F(SettingsServiceTest, MixedOperations_PublishesCorrectEvents) {
  const std::string contentHash = "game_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "setting_key";
  const std::string value = "setting_value";

  m_service->setPlatformValue(PLATFORM_ID, key, value);
  m_service->setGameValue(contentHash, key, value);
  m_service->resetPlatformValue(PLATFORM_ID, key);
  m_service->resetGameValue(contentHash, key);

  EXPECT_EQ(m_platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_platformSettingResetEvents.size(), 1);
  EXPECT_EQ(m_gameSettingResetEvents.size(), 1);

  EXPECT_EQ(m_platformSettingChangedEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_platformSettingChangedEvents[0].value, value);

  EXPECT_EQ(m_gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_gameSettingChangedEvents[0].value, value);

  EXPECT_EQ(m_platformSettingResetEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingResetEvents[0].key, key);

  EXPECT_EQ(m_gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, EventsIsolatedBetweenDifferentKeysAndIds) {
  const std::string contentHash1 = "game_hash_1";
  const std::string contentHash2 = "game_hash_2";
  constexpr int PLATFORM_ID1 = 1;
  constexpr int PLATFORM_ID2 = 2;
  const std::string key1 = "key1";
  const std::string key2 = "key2";
  const std::string value = "test_value";

  m_service->setGameValue(contentHash1, key1, value);
  m_service->setGameValue(contentHash2, key2, value);
  m_service->setPlatformValue(PLATFORM_ID1, key1, value);
  m_service->setPlatformValue(PLATFORM_ID2, key2, value);

  ASSERT_EQ(m_gameSettingChangedEvents.size(), 2);
  ASSERT_EQ(m_platformSettingChangedEvents.size(), 2);

  EXPECT_NE(m_gameSettingChangedEvents[0].contentHash, m_gameSettingChangedEvents[1].contentHash);
  EXPECT_NE(m_gameSettingChangedEvents[0].key, m_gameSettingChangedEvents[1].key);

  EXPECT_NE(m_platformSettingChangedEvents[0].platformId, m_platformSettingChangedEvents[1].platformId);
  EXPECT_NE(m_platformSettingChangedEvents[0].key, m_platformSettingChangedEvents[1].key);
}

TEST_F(SettingsServiceTest, SetValue_GameLevel_DelegatesToGameValue) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  const bool success = m_service->setValueAtLevel(Game, contentHash, PLATFORM_ID, key, value);

  EXPECT_TRUE(success);

  const auto retrievedValue = m_service->getGameValue(contentHash, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(m_gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_gameSettingChangedEvents[0].value, value);

  EXPECT_EQ(m_platformSettingChangedEvents.size(), 0);
}

TEST_F(SettingsServiceTest, SetValue_PlatformLevel_DelegatesToPlatformValue) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  const bool success = m_service->setValueAtLevel(Platform, contentHash, PLATFORM_ID, key, value);

  EXPECT_TRUE(success);

  const auto retrievedValue = m_service->getPlatformValue(PLATFORM_ID, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(m_platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(m_platformSettingChangedEvents[0].platformId, PLATFORM_ID);
  EXPECT_EQ(m_platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_platformSettingChangedEvents[0].value, value);

  EXPECT_EQ(m_gameSettingChangedEvents.size(), 0);
}

//********************************
// Other stuff I guess
//********************************

TEST_F(SettingsServiceTest, GetValue_GameLevel_DelegatesToGameValue) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setGameValue(contentHash, key, value);

  const auto retrievedValue = m_service->getValueAtLevel(Game, contentHash, PLATFORM_ID, key);

  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);
}

TEST_F(SettingsServiceTest, GetValue_PlatformLevel_DelegatesToPlatformValue) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setPlatformValue(PLATFORM_ID, key, value);

  const auto retrievedValue = m_service->getValueAtLevel(Platform, contentHash, PLATFORM_ID, key);

  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);
}

TEST_F(SettingsServiceTest, GetValue_NonExistent_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "non_existent_key";

  const auto gameValue = m_service->getValueAtLevel(Game, contentHash, PLATFORM_ID, key);
  EXPECT_FALSE(gameValue.has_value());

  const auto platformValue = m_service->getValueAtLevel(Platform, contentHash, PLATFORM_ID, key);
  EXPECT_FALSE(platformValue.has_value());
}

TEST_F(SettingsServiceTest, GetValue_GameLevelWithPlatformValue_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setPlatformValue(PLATFORM_ID, key, value);

  const auto retrievedValue = m_service->getValueAtLevel(Game, contentHash, PLATFORM_ID, key);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SettingsServiceTest, GetValue_PlatformLevelWithGameValue_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  m_service->setGameValue(contentHash, key, value);

  const auto retrievedValue = m_service->getValueAtLevel(Platform, contentHash, PLATFORM_ID, key);
  EXPECT_FALSE(retrievedValue.has_value());
}

//********************************
// Session overrides
//********************************

TEST_F(SettingsServiceTest, SessionOverride_WinsOverAllStoredTiers) {
  const std::string contentHash = "hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "rewind-enabled";

  m_service->setGlobalValue(key, "global");
  m_service->setPlatformValue(PLATFORM_ID, key, "platform");
  m_service->setGameValue(contentHash, key, "game");
  EXPECT_EQ(m_service->getEffectiveValue(contentHash, PLATFORM_ID, key), "game");

  m_service->setSessionOverride(key, "session");
  EXPECT_EQ(m_service->getEffectiveValue(contentHash, PLATFORM_ID, key), "session");
}

TEST_F(SettingsServiceTest, SessionOverride_DoesNotAffectStoredTierReads) {
  const std::string contentHash = "hash";
  constexpr int PLATFORM_ID = 1;
  const std::string key = "sync-method";

  m_service->setGameValue(contentHash, key, "audio");
  m_service->setSessionOverride(key, "fixed");

  EXPECT_EQ(m_service->getEffectiveValue(contentHash, PLATFORM_ID, key), "fixed");
  EXPECT_EQ(m_service->getValueAtLevel(Game, contentHash, PLATFORM_ID, key), "audio");
}

TEST_F(SettingsServiceTest, ClearSessionOverrides_RestoresStoredResolution) {
  const std::string key = "picture-mode";
  m_service->setGlobalValue(key, "stretch");
  m_service->setSessionOverride(key, "integer-scale");
  EXPECT_EQ(m_service->getEffectiveValue("", 0, key), "integer-scale");

  m_service->clearSessionOverrides();
  EXPECT_EQ(m_service->getEffectiveValue("", 0, key), "stretch");
}

TEST_F(SettingsServiceTest, SetControllerValue_PublishesEvent) {
  constexpr int PROFILE_ID = 2;
  const std::string contentHash = "hash";
  const std::string key = "rumble-strength";

  EXPECT_TRUE(m_service->setControllerValue("", PROFILE_ID, key, "60"));
  EXPECT_TRUE(m_service->setControllerValue(contentHash, PROFILE_ID, key, "30"));

  EXPECT_EQ(m_service->getControllerValue("", PROFILE_ID, key), "60");
  EXPECT_EQ(m_service->getControllerValue(contentHash, PROFILE_ID, key), "30");

  ASSERT_EQ(m_controllerSettingChangedEvents.size(), 2);
  EXPECT_EQ(m_controllerSettingChangedEvents[0].profileId, PROFILE_ID);
  EXPECT_EQ(m_controllerSettingChangedEvents[0].contentHash, "");
  EXPECT_EQ(m_controllerSettingChangedEvents[0].key, key);
  EXPECT_EQ(m_controllerSettingChangedEvents[0].value, "60");
  EXPECT_EQ(m_controllerSettingChangedEvents[1].profileId, PROFILE_ID);
  EXPECT_EQ(m_controllerSettingChangedEvents[1].contentHash, contentHash);
  EXPECT_EQ(m_controllerSettingChangedEvents[1].value, "30");

  EXPECT_TRUE(m_controllerSettingResetEvents.empty());
  EXPECT_TRUE(m_gameSettingChangedEvents.empty()) << "a controller write published a game event";
  EXPECT_TRUE(m_platformSettingChangedEvents.empty()) << "a controller write published a platform event";
}

TEST_F(SettingsServiceTest, ResetControllerValue_PublishesEvent) {
  constexpr int PROFILE_ID = 2;
  const std::string contentHash = "hash";
  const std::string key = "light-bar-color";

  m_service->setControllerValue(contentHash, PROFILE_ID, key, "#123456");
  EXPECT_TRUE(m_service->resetControllerValue(contentHash, PROFILE_ID, key));
  EXPECT_FALSE(m_service->getControllerValue(contentHash, PROFILE_ID, key).has_value());

  EXPECT_TRUE(m_service->resetControllerValue("", PROFILE_ID, key));

  ASSERT_EQ(m_controllerSettingResetEvents.size(), 2);
  EXPECT_EQ(m_controllerSettingResetEvents[0].profileId, PROFILE_ID);
  EXPECT_EQ(m_controllerSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(m_controllerSettingResetEvents[0].key, key);
  EXPECT_EQ(m_controllerSettingResetEvents[1].profileId, PROFILE_ID);
  EXPECT_EQ(m_controllerSettingResetEvents[1].contentHash, "");
  EXPECT_EQ(m_controllerSettingResetEvents[1].key, key);

  EXPECT_TRUE(m_gameSettingResetEvents.empty()) << "a controller reset published a game event";
}

TEST_F(SettingsServiceTest, ControllerEvents_NotPublishedForAnotherProfile) {
  const std::string key = "rumble-strength";

  m_service->setControllerValue("", 1, key, "80");
  m_service->resetControllerValue("", 1, key);

  ASSERT_EQ(m_controllerSettingChangedEvents.size(), 1);
  ASSERT_EQ(m_controllerSettingResetEvents.size(), 1);
  EXPECT_EQ(m_controllerSettingChangedEvents[0].profileId, 1);
  EXPECT_EQ(m_controllerSettingResetEvents[0].profileId, 1);
  EXPECT_FALSE(m_service->getControllerValue("", 2, key).has_value());
}

TEST_F(SettingsServiceTest, ControllerEffectiveValue_ResolutionOrder) {
  constexpr int PROFILE_ID = 1;
  const std::string contentHash = "hash";
  const std::string key = "rumble-strength";

  EXPECT_FALSE(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key).has_value());

  m_service->setGlobalValue(key, "global");
  EXPECT_FALSE(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key).has_value())
      << "a controller setting fell back to the global tier";

  m_service->setControllerValue("", PROFILE_ID, key, "profile");
  EXPECT_EQ(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key), "profile");
  EXPECT_EQ(m_service->getControllerEffectiveValue("", PROFILE_ID, key), "profile");

  m_service->setControllerValue(contentHash, PROFILE_ID, key, "game");
  EXPECT_EQ(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key), "game");
  EXPECT_EQ(m_service->getControllerEffectiveValue("", PROFILE_ID, key), "profile");
  EXPECT_EQ(m_service->getControllerEffectiveValue("other-hash", PROFILE_ID, key), "profile");
  EXPECT_FALSE(m_service->getControllerEffectiveValue(contentHash, 2, key).has_value())
      << "one profile's values leaked into another";

  m_service->setSessionOverride(key, "session");
  EXPECT_EQ(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key), "session");
  EXPECT_EQ(m_service->getControllerEffectiveValue("", 2, key), "session");
  EXPECT_EQ(m_service->getControllerValue(contentHash, PROFILE_ID, key), "game")
      << "a session override changed a stored value";

  m_service->clearSessionOverrides();
  EXPECT_EQ(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key), "game");

  m_service->resetControllerValue(contentHash, PROFILE_ID, key);
  EXPECT_EQ(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key), "profile");

  m_service->resetControllerValue("", PROFILE_ID, key);
  EXPECT_FALSE(m_service->getControllerEffectiveValue(contentHash, PROFILE_ID, key).has_value());
}

} // namespace firelight::settings

#include "../../../src/app/settings/settings_service.hpp"
#include "../../../src/app/settings/sqlite_settings_repository.hpp"
#include <firelight/event_dispatcher.hpp>
#include <filesystem>
#include <gtest/gtest.h>

namespace firelight::settings {

class SettingsServiceTest : public testing::Test {
protected:
  std::unique_ptr<SqliteSettingsRepository> repository;
  std::unique_ptr<SettingsService> service;

  // Event handlers
  ScopedConnection platformSettingChangedHandler;
  ScopedConnection platformSettingResetHandler;
  ScopedConnection gameSettingChangedHandler;
  ScopedConnection gameSettingResetHandler;

  // Event storage
  std::vector<PlatformSettingChangedEvent> platformSettingChangedEvents;
  std::vector<PlatformSettingResetEvent> platformSettingResetEvents;
  std::vector<GameSettingChangedEvent> gameSettingChangedEvents;
  std::vector<GameSettingResetEvent> gameSettingResetEvents;

  void SetUp() override {
    repository = std::make_unique<SqliteSettingsRepository>(":memory:");
    service = std::make_unique<SettingsService>(*repository);

    platformSettingChangedHandler =
        EventDispatcher::instance().subscribe<PlatformSettingChangedEvent>(
            [this](const PlatformSettingChangedEvent &event) {
              platformSettingChangedEvents.push_back(event);
            });

    platformSettingResetHandler =
        EventDispatcher::instance().subscribe<PlatformSettingResetEvent>(
            [this](const PlatformSettingResetEvent &event) {
              platformSettingResetEvents.push_back(event);
            });

    gameSettingChangedHandler =
        EventDispatcher::instance().subscribe<GameSettingChangedEvent>(
            [this](const GameSettingChangedEvent &event) {
              gameSettingChangedEvents.push_back(event);
            });

    gameSettingResetHandler =
        EventDispatcher::instance().subscribe<GameSettingResetEvent>(
            [this](const GameSettingResetEvent &event) {
              gameSettingResetEvents.push_back(event);
            });
  }

  void TearDown() override {
    service.reset();
    repository.reset();

    platformSettingChangedEvents.clear();
    platformSettingResetEvents.clear();
    gameSettingChangedEvents.clear();
    gameSettingResetEvents.clear();
  }
};

// Platform Value Tests
TEST_F(SettingsServiceTest, GetPlatformValue_NonExistentReturnsNullopt) {
  const int platformId = 1;
  const std::string key = "test_key";

  auto value = service->getPlatformValue(platformId, key);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SettingsServiceTest, SetPlatformValue_Success_PublishesEvent) {
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  bool success = service->setPlatformValue(platformId, key, value);

  EXPECT_TRUE(success);

  auto retrievedValue = service->getPlatformValue(platformId, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(platformSettingChangedEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(platformSettingChangedEvents[0].value, value);
}

TEST_F(SettingsServiceTest, SetPlatformValue_Update_PublishesNewEvent) {
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string initialValue = "initial_value";
  const std::string updatedValue = "updated_value";

  service->setPlatformValue(platformId, key, initialValue);
  service->setPlatformValue(platformId, key, updatedValue);

  ASSERT_EQ(platformSettingChangedEvents.size(), 2);
  EXPECT_EQ(platformSettingChangedEvents[0].value, initialValue);
  EXPECT_EQ(platformSettingChangedEvents[1].value, updatedValue);
}

TEST_F(SettingsServiceTest, ResetPlatformValue_Success_PublishesEvent) {
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setPlatformValue(platformId, key, value);
  bool resetSuccess = service->resetPlatformValue(platformId, key);

  EXPECT_TRUE(resetSuccess);
  EXPECT_FALSE(service->getPlatformValue(platformId, key).has_value());

  ASSERT_EQ(platformSettingChangedEvents.size(), 1);
  ASSERT_EQ(platformSettingResetEvents.size(), 1);
  EXPECT_EQ(platformSettingResetEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, ResetPlatformValue_NonExistent_PublishesEvent) {
  const int platformId = 1;
  const std::string key = "non_existent_key";

  bool resetSuccess = service->resetPlatformValue(platformId, key);

  EXPECT_TRUE(resetSuccess);

  // Should still publish event even if key didn't exist
  ASSERT_EQ(platformSettingResetEvents.size(), 1);
  EXPECT_EQ(platformSettingResetEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingResetEvents[0].key, key);
}

// Game Value Tests
TEST_F(SettingsServiceTest, GetGameValue_NonExistentReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";

  auto value = service->getGameValue(contentHash, key);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SettingsServiceTest, SetGameValue_Success_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string value = "test_value";

  bool success = service->setGameValue(contentHash, key, value);

  EXPECT_TRUE(success);

  auto retrievedValue = service->getGameValue(contentHash, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(gameSettingChangedEvents[0].value, value);
}

TEST_F(SettingsServiceTest, SetGameValue_Update_PublishesNewEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string initialValue = "initial_value";
  const std::string updatedValue = "updated_value";

  service->setGameValue(contentHash, key, initialValue);
  service->setGameValue(contentHash, key, updatedValue);

  ASSERT_EQ(gameSettingChangedEvents.size(), 2);
  EXPECT_EQ(gameSettingChangedEvents[0].value, initialValue);
  EXPECT_EQ(gameSettingChangedEvents[1].value, updatedValue);
}

TEST_F(SettingsServiceTest, ResetGameValue_Success_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setGameValue(contentHash, key, value);
  bool resetSuccess = service->resetGameValue(contentHash, key);

  EXPECT_TRUE(resetSuccess);
  EXPECT_FALSE(service->getGameValue(contentHash, key).has_value());

  ASSERT_EQ(gameSettingChangedEvents.size(), 1);
  ASSERT_EQ(gameSettingResetEvents.size(), 1);
  EXPECT_EQ(gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, ResetGameValue_NonExistent_PublishesEvent) {
  const std::string contentHash = "test_content_hash";
  const std::string key = "non_existent_key";

  bool resetSuccess = service->resetGameValue(contentHash, key);

  EXPECT_TRUE(resetSuccess);

  // Should still publish event even if key didn't exist
  ASSERT_EQ(gameSettingResetEvents.size(), 1);
  EXPECT_EQ(gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingResetEvents[0].key, key);
}

// Integration Tests
TEST_F(SettingsServiceTest, MixedOperations_PublishesCorrectEvents) {
  const std::string contentHash = "game_hash";
  const int platformId = 1;
  const std::string key = "setting_key";
  const std::string value = "setting_value";

  service->setPlatformValue(platformId, key, value);
  service->setGameValue(contentHash, key, value);
  service->resetPlatformValue(platformId, key);
  service->resetGameValue(contentHash, key);

  EXPECT_EQ(platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(platformSettingResetEvents.size(), 1);
  EXPECT_EQ(gameSettingResetEvents.size(), 1);

  EXPECT_EQ(platformSettingChangedEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(platformSettingChangedEvents[0].value, value);

  EXPECT_EQ(gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(gameSettingChangedEvents[0].value, value);

  EXPECT_EQ(platformSettingResetEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingResetEvents[0].key, key);

  EXPECT_EQ(gameSettingResetEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingResetEvents[0].key, key);
}

TEST_F(SettingsServiceTest, EventsIsolatedBetweenDifferentKeysAndIds) {
  const std::string contentHash1 = "game_hash_1";
  const std::string contentHash2 = "game_hash_2";
  const int platformId1 = 1;
  const int platformId2 = 2;
  const std::string key1 = "key1";
  const std::string key2 = "key2";
  const std::string value = "test_value";

  service->setGameValue(contentHash1, key1, value);
  service->setGameValue(contentHash2, key2, value);
  service->setPlatformValue(platformId1, key1, value);
  service->setPlatformValue(platformId2, key2, value);

  // Each operation should generate a separate event
  ASSERT_EQ(gameSettingChangedEvents.size(), 2);
  ASSERT_EQ(platformSettingChangedEvents.size(), 2);

  EXPECT_NE(gameSettingChangedEvents[0].contentHash,
            gameSettingChangedEvents[1].contentHash);
  EXPECT_NE(gameSettingChangedEvents[0].key, gameSettingChangedEvents[1].key);

  EXPECT_NE(platformSettingChangedEvents[0].platformId,
            platformSettingChangedEvents[1].platformId);
  EXPECT_NE(platformSettingChangedEvents[0].key,
            platformSettingChangedEvents[1].key);
}

// Delegating setValue Tests
TEST_F(SettingsServiceTest, SetValue_GameLevel_DelegatesToGameValue) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  bool success = service->setValue(Game, contentHash, platformId, key, value);

  EXPECT_TRUE(success);

  auto retrievedValue = service->getGameValue(contentHash, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(gameSettingChangedEvents.size(), 1);
  EXPECT_EQ(gameSettingChangedEvents[0].contentHash, contentHash);
  EXPECT_EQ(gameSettingChangedEvents[0].key, key);
  EXPECT_EQ(gameSettingChangedEvents[0].value, value);

  EXPECT_EQ(platformSettingChangedEvents.size(), 0);
}

TEST_F(SettingsServiceTest, SetValue_PlatformLevel_DelegatesToPlatformValue) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  bool success =
      service->setValue(Platform, contentHash, platformId, key, value);

  EXPECT_TRUE(success);

  auto retrievedValue = service->getPlatformValue(platformId, key);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);

  ASSERT_EQ(platformSettingChangedEvents.size(), 1);
  EXPECT_EQ(platformSettingChangedEvents[0].platformId, platformId);
  EXPECT_EQ(platformSettingChangedEvents[0].key, key);
  EXPECT_EQ(platformSettingChangedEvents[0].value, value);

  EXPECT_EQ(gameSettingChangedEvents.size(), 0);
}

// Delegating getValue Tests
TEST_F(SettingsServiceTest, GetValue_GameLevel_DelegatesToGameValue) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setGameValue(contentHash, key, value);

  auto retrievedValue = service->getValue(Game, contentHash, platformId, key);

  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);
}

TEST_F(SettingsServiceTest, GetValue_PlatformLevel_DelegatesToPlatformValue) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setPlatformValue(platformId, key, value);

  auto retrievedValue =
      service->getValue(Platform, contentHash, platformId, key);

  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), value);
}

TEST_F(SettingsServiceTest, GetValue_NonExistent_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "non_existent_key";

  auto gameValue = service->getValue(Game, contentHash, platformId, key);
  EXPECT_FALSE(gameValue.has_value());

  auto platformValue =
      service->getValue(Platform, contentHash, platformId, key);
  EXPECT_FALSE(platformValue.has_value());
}

TEST_F(SettingsServiceTest,
       GetValue_GameLevelWithPlatformValue_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setPlatformValue(platformId, key, value);

  auto retrievedValue = service->getValue(Game, contentHash, platformId, key);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SettingsServiceTest,
       GetValue_PlatformLevelWithGameValue_ReturnsNullopt) {
  const std::string contentHash = "test_content_hash";
  const int platformId = 1;
  const std::string key = "test_key";
  const std::string value = "test_value";

  service->setGameValue(contentHash, key, value);

  auto retrievedValue =
      service->getValue(Platform, contentHash, platformId, key);
  EXPECT_FALSE(retrievedValue.has_value());
}

} // namespace firelight::settings
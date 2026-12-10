#include <firelight/settings/sqlite_settings_repository.hpp>

#include <SQLiteCpp/Database.h>
#include <filesystem>
#include <gtest/gtest.h>

namespace firelight::settings {

class SqliteSettingsRepositoryTest : public testing::Test {
protected:
  std::unique_ptr<SqliteSettingsRepository> m_repository;

  void SetUp() override { m_repository = std::make_unique<SqliteSettingsRepository>(":memory:"); }

  void TearDown() override { m_repository.reset(); }
};

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_NonExistentReturnsNullopt) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";

  const auto value = m_repository->getPlatformValue(PLATFORM_ID, KEY);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_AfterSet) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto EXPECTED_VALUE = "test_value";

  const bool success = m_repository->setPlatformValue(PLATFORM_ID, KEY, EXPECTED_VALUE);
  EXPECT_TRUE(success);

  const auto value = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(value.value(), EXPECTED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_DifferentPlatforms) {
  constexpr int PLATFORM_ID_1 = 1;
  constexpr int PLATFORM_ID_2 = 2;
  constexpr auto KEY = "test_key";
  constexpr auto VALUE_1 = "value_for_platform_1";
  constexpr auto VALUE_2 = "value_for_platform_2";

  m_repository->setPlatformValue(PLATFORM_ID_1, KEY, VALUE_1);
  m_repository->setPlatformValue(PLATFORM_ID_2, KEY, VALUE_2);

  const auto retrievedValue1 = m_repository->getPlatformValue(PLATFORM_ID_1, KEY);
  const auto retrievedValue2 = m_repository->getPlatformValue(PLATFORM_ID_2, KEY);

  ASSERT_TRUE(retrievedValue1.has_value());
  ASSERT_TRUE(retrievedValue2.has_value());
  EXPECT_EQ(retrievedValue1.value(), VALUE_1);
  EXPECT_EQ(retrievedValue2.value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_DifferentKeys) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setPlatformValue(PLATFORM_ID, KEY_1, VALUE_1);
  m_repository->setPlatformValue(PLATFORM_ID, KEY_2, VALUE_2);

  const auto retrievedValue1 = m_repository->getPlatformValue(PLATFORM_ID, KEY_1);
  const auto retrievedValue2 = m_repository->getPlatformValue(PLATFORM_ID, KEY_2);

  ASSERT_TRUE(retrievedValue1.has_value());
  ASSERT_TRUE(retrievedValue2.has_value());
  EXPECT_EQ(retrievedValue1.value(), VALUE_1);
  EXPECT_EQ(retrievedValue2.value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_UpdateExisting) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto UPDATED_VALUE = "updated_value";

  m_repository->setPlatformValue(PLATFORM_ID, KEY, INITIAL_VALUE);
  const auto value1 = m_repository->getPlatformValue(PLATFORM_ID, KEY);

  m_repository->setPlatformValue(PLATFORM_ID, KEY, UPDATED_VALUE);
  const auto value2 = m_repository->getPlatformValue(PLATFORM_ID, KEY);

  ASSERT_TRUE(value1.has_value());
  ASSERT_TRUE(value2.has_value());
  EXPECT_EQ(value1.value(), INITIAL_VALUE);
  EXPECT_EQ(value2.value(), UPDATED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GetPlatformValue_EmptyValue) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto EMPTY_VALUE = "";

  m_repository->setPlatformValue(PLATFORM_ID, KEY, EMPTY_VALUE);
  const auto value = m_repository->getPlatformValue(PLATFORM_ID, KEY);

  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(value.value(), EMPTY_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetPlatformValue_CreatesNewRecord) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "new_key";
  constexpr auto VALUE = "new_value";

  EXPECT_FALSE(m_repository->getPlatformValue(PLATFORM_ID, KEY).has_value());

  m_repository->setPlatformValue(PLATFORM_ID, KEY, VALUE);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetPlatformValue_UpdatesExistingRecord) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "existing_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto UPDATED_VALUE = "updated_value";

  m_repository->setPlatformValue(PLATFORM_ID, KEY, INITIAL_VALUE);
  m_repository->setPlatformValue(PLATFORM_ID, KEY, UPDATED_VALUE);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), UPDATED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetPlatformValue_MultiplePlatformsAndKeys) {
  constexpr int PLATFORM_ID_1 = 1;
  constexpr int PLATFORM_ID_2 = 2;
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";
  constexpr auto VALUE_3 = "value3";
  constexpr auto VALUE_4 = "value4";

  m_repository->setPlatformValue(PLATFORM_ID_1, KEY_1, VALUE_1);
  m_repository->setPlatformValue(PLATFORM_ID_1, KEY_2, VALUE_2);
  m_repository->setPlatformValue(PLATFORM_ID_2, KEY_1, VALUE_3);
  m_repository->setPlatformValue(PLATFORM_ID_2, KEY_2, VALUE_4);

  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID_1, KEY_1).value(), VALUE_1);
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID_1, KEY_2).value(), VALUE_2);
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID_2, KEY_1).value(), VALUE_3);
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID_2, KEY_2).value(), VALUE_4);
}

TEST_F(SqliteSettingsRepositoryTest, SetPlatformValue_WithSpecialCharacters) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "special_key";
  constexpr auto VALUE = "Value with spaces, symbols: !@#$%^&*()";

  m_repository->setPlatformValue(PLATFORM_ID, KEY, VALUE);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, ResetPlatformValue_RemovesExistingValue) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto VALUE = "test_value";

  const bool setSuccess = m_repository->setPlatformValue(PLATFORM_ID, KEY, VALUE);
  EXPECT_TRUE(setSuccess);
  EXPECT_TRUE(m_repository->getPlatformValue(PLATFORM_ID, KEY).has_value());

  const bool resetSuccess = m_repository->resetPlatformValue(PLATFORM_ID, KEY);
  EXPECT_TRUE(resetSuccess);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, ResetPlatformValue_NonExistentKeyNoError) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "non_existent_key";

  m_repository->resetPlatformValue(PLATFORM_ID, KEY);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, ResetPlatformValue_OnlyRemovesSpecificKey) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setPlatformValue(PLATFORM_ID, KEY_1, VALUE_1);
  m_repository->setPlatformValue(PLATFORM_ID, KEY_2, VALUE_2);

  m_repository->resetPlatformValue(PLATFORM_ID, KEY_1);

  EXPECT_FALSE(m_repository->getPlatformValue(PLATFORM_ID, KEY_1).has_value());
  EXPECT_TRUE(m_repository->getPlatformValue(PLATFORM_ID, KEY_2).has_value());
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID, KEY_2).value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, ResetPlatformValue_OnlyRemovesSpecificPlatform) {
  constexpr int PLATFORM_ID_1 = 1;
  constexpr int PLATFORM_ID_2 = 2;
  constexpr auto KEY = "test_key";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setPlatformValue(PLATFORM_ID_1, KEY, VALUE_1);
  m_repository->setPlatformValue(PLATFORM_ID_2, KEY, VALUE_2);

  m_repository->resetPlatformValue(PLATFORM_ID_1, KEY);

  EXPECT_FALSE(m_repository->getPlatformValue(PLATFORM_ID_1, KEY).has_value());
  EXPECT_TRUE(m_repository->getPlatformValue(PLATFORM_ID_2, KEY).has_value());
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID_2, KEY).value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, ResetPlatformValue_CanSetAfterReset) {
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto NEW_VALUE = "new_value";

  m_repository->setPlatformValue(PLATFORM_ID, KEY, INITIAL_VALUE);
  m_repository->resetPlatformValue(PLATFORM_ID, KEY);
  m_repository->setPlatformValue(PLATFORM_ID, KEY, NEW_VALUE);

  const auto retrievedValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), NEW_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_NonExistentReturnsNullopt) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";

  const auto value = m_repository->getGameValue(CONTENT_HASH, KEY);

  EXPECT_FALSE(value.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_AfterSet) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";
  constexpr auto EXPECTED_VALUE = "test_value";

  const bool success = m_repository->setGameValue(CONTENT_HASH, KEY, EXPECTED_VALUE);
  EXPECT_TRUE(success);

  const auto value = m_repository->getGameValue(CONTENT_HASH, KEY);
  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(value.value(), EXPECTED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_DifferentContentHashes) {
  constexpr auto CONTENT_HASH_1 = "content_hash_1";
  constexpr auto CONTENT_HASH_2 = "content_hash_2";
  constexpr auto KEY = "test_key";
  constexpr auto VALUE_1 = "value_for_hash_1";
  constexpr auto VALUE_2 = "value_for_hash_2";

  m_repository->setGameValue(CONTENT_HASH_1, KEY, VALUE_1);
  m_repository->setGameValue(CONTENT_HASH_2, KEY, VALUE_2);

  const auto retrievedValue1 = m_repository->getGameValue(CONTENT_HASH_1, KEY);
  const auto retrievedValue2 = m_repository->getGameValue(CONTENT_HASH_2, KEY);

  ASSERT_TRUE(retrievedValue1.has_value());
  ASSERT_TRUE(retrievedValue2.has_value());
  EXPECT_EQ(retrievedValue1.value(), VALUE_1);
  EXPECT_EQ(retrievedValue2.value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_DifferentKeys) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setGameValue(CONTENT_HASH, KEY_1, VALUE_1);
  m_repository->setGameValue(CONTENT_HASH, KEY_2, VALUE_2);

  const auto retrievedValue1 = m_repository->getGameValue(CONTENT_HASH, KEY_1);
  const auto retrievedValue2 = m_repository->getGameValue(CONTENT_HASH, KEY_2);

  ASSERT_TRUE(retrievedValue1.has_value());
  ASSERT_TRUE(retrievedValue2.has_value());
  EXPECT_EQ(retrievedValue1.value(), VALUE_1);
  EXPECT_EQ(retrievedValue2.value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_UpdateExisting) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto UPDATED_VALUE = "updated_value";

  m_repository->setGameValue(CONTENT_HASH, KEY, INITIAL_VALUE);
  const auto value1 = m_repository->getGameValue(CONTENT_HASH, KEY);

  m_repository->setGameValue(CONTENT_HASH, KEY, UPDATED_VALUE);
  const auto value2 = m_repository->getGameValue(CONTENT_HASH, KEY);

  ASSERT_TRUE(value1.has_value());
  ASSERT_TRUE(value2.has_value());
  EXPECT_EQ(value1.value(), INITIAL_VALUE);
  EXPECT_EQ(value2.value(), UPDATED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GetGameValue_EmptyValue) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";
  constexpr auto EMPTY_VALUE = "";

  m_repository->setGameValue(CONTENT_HASH, KEY, EMPTY_VALUE);
  const auto value = m_repository->getGameValue(CONTENT_HASH, KEY);

  ASSERT_TRUE(value.has_value());
  EXPECT_EQ(value.value(), EMPTY_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetGameValue_CreatesNewRecord) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "new_key";
  constexpr auto VALUE = "new_value";

  EXPECT_FALSE(m_repository->getGameValue(CONTENT_HASH, KEY).has_value());

  m_repository->setGameValue(CONTENT_HASH, KEY, VALUE);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetGameValue_UpdatesExistingRecord) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "existing_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto UPDATED_VALUE = "updated_value";

  m_repository->setGameValue(CONTENT_HASH, KEY, INITIAL_VALUE);
  m_repository->setGameValue(CONTENT_HASH, KEY, UPDATED_VALUE);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), UPDATED_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, SetGameValue_MultipleContentHashesAndKeys) {
  constexpr auto CONTENT_HASH_1 = "hash1";
  constexpr auto CONTENT_HASH_2 = "hash2";
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";
  constexpr auto VALUE_3 = "value3";
  constexpr auto VALUE_4 = "value4";

  m_repository->setGameValue(CONTENT_HASH_1, KEY_1, VALUE_1);
  m_repository->setGameValue(CONTENT_HASH_1, KEY_2, VALUE_2);
  m_repository->setGameValue(CONTENT_HASH_2, KEY_1, VALUE_3);
  m_repository->setGameValue(CONTENT_HASH_2, KEY_2, VALUE_4);

  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH_1, KEY_1).value(), VALUE_1);
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH_1, KEY_2).value(), VALUE_2);
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH_2, KEY_1).value(), VALUE_3);
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH_2, KEY_2).value(), VALUE_4);
}

TEST_F(SqliteSettingsRepositoryTest, SetGameValue_WithSpecialCharacters) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "special_key";
  constexpr auto VALUE = "Value with spaces, symbols: !@#$%^&*()";

  m_repository->setGameValue(CONTENT_HASH, KEY, VALUE);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, ResetGameValue_RemovesExistingValue) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";
  constexpr auto VALUE = "test_value";

  const bool setSuccess = m_repository->setGameValue(CONTENT_HASH, KEY, VALUE);
  EXPECT_TRUE(setSuccess);
  EXPECT_TRUE(m_repository->getGameValue(CONTENT_HASH, KEY).has_value());

  const bool resetSuccess = m_repository->resetGameValue(CONTENT_HASH, KEY);
  EXPECT_TRUE(resetSuccess);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, ResetGameValue_NonExistentKeyNoError) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "non_existent_key";

  m_repository->resetGameValue(CONTENT_HASH, KEY);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  EXPECT_FALSE(retrievedValue.has_value());
}

TEST_F(SqliteSettingsRepositoryTest, ResetGameValue_OnlyRemovesSpecificKey) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY_1 = "key1";
  constexpr auto KEY_2 = "key2";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setGameValue(CONTENT_HASH, KEY_1, VALUE_1);
  m_repository->setGameValue(CONTENT_HASH, KEY_2, VALUE_2);

  m_repository->resetGameValue(CONTENT_HASH, KEY_1);

  EXPECT_FALSE(m_repository->getGameValue(CONTENT_HASH, KEY_1).has_value());
  EXPECT_TRUE(m_repository->getGameValue(CONTENT_HASH, KEY_2).has_value());
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH, KEY_2).value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, ResetGameValue_OnlyRemovesSpecificContentHash) {
  constexpr auto CONTENT_HASH_1 = "hash1";
  constexpr auto CONTENT_HASH_2 = "hash2";
  constexpr auto KEY = "test_key";
  constexpr auto VALUE_1 = "value1";
  constexpr auto VALUE_2 = "value2";

  m_repository->setGameValue(CONTENT_HASH_1, KEY, VALUE_1);
  m_repository->setGameValue(CONTENT_HASH_2, KEY, VALUE_2);

  m_repository->resetGameValue(CONTENT_HASH_1, KEY);

  EXPECT_FALSE(m_repository->getGameValue(CONTENT_HASH_1, KEY).has_value());
  EXPECT_TRUE(m_repository->getGameValue(CONTENT_HASH_2, KEY).has_value());
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH_2, KEY).value(), VALUE_2);
}

TEST_F(SqliteSettingsRepositoryTest, ResetGameValue_CanSetAfterReset) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr auto KEY = "test_key";
  constexpr auto INITIAL_VALUE = "initial_value";
  constexpr auto NEW_VALUE = "new_value";

  m_repository->setGameValue(CONTENT_HASH, KEY, INITIAL_VALUE);
  m_repository->resetGameValue(CONTENT_HASH, KEY);
  m_repository->setGameValue(CONTENT_HASH, KEY, NEW_VALUE);

  const auto retrievedValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  ASSERT_TRUE(retrievedValue.has_value());
  EXPECT_EQ(retrievedValue.value(), NEW_VALUE);
}

TEST_F(SqliteSettingsRepositoryTest, GameValue_IsolatedFromPlatformValue) {
  constexpr auto CONTENT_HASH = "test_content_hash";
  constexpr int PLATFORM_ID = 1;
  constexpr auto KEY = "test_key";
  constexpr auto GAME_VALUE = "game_value";
  constexpr auto PLATFORM_VALUE = "platform_value";

  m_repository->setGameValue(CONTENT_HASH, KEY, GAME_VALUE);
  m_repository->setPlatformValue(PLATFORM_ID, KEY, PLATFORM_VALUE);

  const auto retrievedGameValue = m_repository->getGameValue(CONTENT_HASH, KEY);
  const auto retrievedPlatformValue = m_repository->getPlatformValue(PLATFORM_ID, KEY);

  ASSERT_TRUE(retrievedGameValue.has_value());
  ASSERT_TRUE(retrievedPlatformValue.has_value());
  EXPECT_EQ(retrievedGameValue.value(), GAME_VALUE);
  EXPECT_EQ(retrievedPlatformValue.value(), PLATFORM_VALUE);

  m_repository->resetGameValue(CONTENT_HASH, KEY);
  EXPECT_FALSE(m_repository->getGameValue(CONTENT_HASH, KEY).has_value());
  EXPECT_TRUE(m_repository->getPlatformValue(PLATFORM_ID, KEY).has_value());
}

TEST_F(SqliteSettingsRepositoryTest, GlobalValue_SetGetReset) {
  constexpr auto KEY = "rewind-enabled";

  EXPECT_FALSE(m_repository->getGlobalValue(KEY).has_value());

  EXPECT_TRUE(m_repository->setGlobalValue(KEY, "true"));
  ASSERT_TRUE(m_repository->getGlobalValue(KEY).has_value());
  EXPECT_EQ(m_repository->getGlobalValue(KEY).value(), "true");

  EXPECT_TRUE(m_repository->setGlobalValue(KEY, "false"));
  EXPECT_EQ(m_repository->getGlobalValue(KEY).value(), "false");

  EXPECT_TRUE(m_repository->resetGlobalValue(KEY));
  EXPECT_FALSE(m_repository->getGlobalValue(KEY).has_value());
}

TEST_F(SqliteSettingsRepositoryTest, GlobalValue_IsolatedFromOtherLevels) {
  constexpr auto CONTENT_HASH = "hash";
  constexpr int PLATFORM_ID = 3;
  constexpr auto KEY = "aspect-ratio";

  m_repository->setGlobalValue(KEY, "global");
  m_repository->setPlatformValue(PLATFORM_ID, KEY, "platform");
  m_repository->setGameValue(CONTENT_HASH, KEY, "game");

  EXPECT_EQ(m_repository->getGlobalValue(KEY).value(), "global");
  EXPECT_EQ(m_repository->getPlatformValue(PLATFORM_ID, KEY).value(), "platform");
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH, KEY).value(), "game");
}

TEST_F(SqliteSettingsRepositoryTest, GetEffectiveValue_ResolutionOrder) {
  constexpr auto CONTENT_HASH = "hash";
  constexpr int PLATFORM_ID = 3;
  constexpr auto KEY = "aspect-ratio";
  constexpr auto DEF = "catalog-default";

  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), DEF);

  m_repository->setGlobalValue(KEY, "global");
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), "global");

  m_repository->setPlatformValue(PLATFORM_ID, KEY, "platform");
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), "platform");

  m_repository->setGameValue(CONTENT_HASH, KEY, "game");
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), "game");

  m_repository->resetGameValue(CONTENT_HASH, KEY);
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), "platform");

  m_repository->resetPlatformValue(PLATFORM_ID, KEY);
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), "global");

  m_repository->resetGlobalValue(KEY);
  EXPECT_EQ(m_repository->getEffectiveValue(CONTENT_HASH, PLATFORM_ID, KEY, DEF), DEF);
}

TEST_F(SqliteSettingsRepositoryTest, ControllerValue_SetGetReset) {
  constexpr int PROFILE_ID = 4;
  constexpr auto CONTENT_HASH = "hash";
  constexpr auto KEY = "rumble-strength";

  EXPECT_FALSE(m_repository->getControllerValue("", PROFILE_ID, KEY).has_value());

  EXPECT_TRUE(m_repository->setControllerValue("", PROFILE_ID, KEY, "75"));
  EXPECT_EQ(m_repository->getControllerValue("", PROFILE_ID, KEY), "75");

  EXPECT_TRUE(m_repository->setControllerValue("", PROFILE_ID, KEY, "50"));
  EXPECT_EQ(m_repository->getControllerValue("", PROFILE_ID, KEY), "50");

  EXPECT_TRUE(m_repository->setControllerValue(CONTENT_HASH, PROFILE_ID, KEY, "20"));
  EXPECT_EQ(m_repository->getControllerValue(CONTENT_HASH, PROFILE_ID, KEY), "20");

  EXPECT_TRUE(m_repository->resetControllerValue(CONTENT_HASH, PROFILE_ID, KEY));
  EXPECT_FALSE(m_repository->getControllerValue(CONTENT_HASH, PROFILE_ID, KEY).has_value());
  EXPECT_EQ(m_repository->getControllerValue("", PROFILE_ID, KEY), "50");

  EXPECT_TRUE(m_repository->resetControllerValue("", PROFILE_ID, KEY));
  EXPECT_FALSE(m_repository->getControllerValue("", PROFILE_ID, KEY).has_value());
}

TEST_F(SqliteSettingsRepositoryTest, ControllerValue_IsolatedBetweenProfilesAndTiers) {
  constexpr auto KEY = "light-bar-color";

  m_repository->setControllerValue("", 1, KEY, "#ff0000");
  m_repository->setControllerValue("", 2, KEY, "#00ff00");
  m_repository->setControllerValue("hash-a", 1, KEY, "#0000ff");

  EXPECT_EQ(m_repository->getControllerValue("", 1, KEY), "#ff0000");
  EXPECT_EQ(m_repository->getControllerValue("", 2, KEY), "#00ff00");
  EXPECT_EQ(m_repository->getControllerValue("hash-a", 1, KEY), "#0000ff");
  EXPECT_FALSE(m_repository->getControllerValue("hash-a", 2, KEY).has_value());
  EXPECT_FALSE(m_repository->getControllerValue("hash-b", 1, KEY).has_value());

  m_repository->resetControllerValue("", 1, KEY);
  EXPECT_FALSE(m_repository->getControllerValue("", 1, KEY).has_value());
  EXPECT_EQ(m_repository->getControllerValue("", 2, KEY), "#00ff00");
  EXPECT_EQ(m_repository->getControllerValue("hash-a", 1, KEY), "#0000ff");
}

TEST_F(SqliteSettingsRepositoryTest, ControllerValue_IsolatedFromOtherLevels) {
  constexpr auto CONTENT_HASH = "hash";
  constexpr int ID = 3;
  constexpr auto KEY = "rumble-strength";

  m_repository->setGlobalValue(KEY, "global");
  m_repository->setPlatformValue(ID, KEY, "platform");
  m_repository->setGameValue(CONTENT_HASH, KEY, "game");

  EXPECT_FALSE(m_repository->getControllerValue("", ID, KEY).has_value());
  EXPECT_FALSE(m_repository->getControllerValue(CONTENT_HASH, ID, KEY).has_value());

  m_repository->setControllerValue("", ID, KEY, "profile");
  m_repository->setControllerValue(CONTENT_HASH, ID, KEY, "game-profile");

  EXPECT_EQ(m_repository->getGlobalValue(KEY), "global");
  EXPECT_EQ(m_repository->getPlatformValue(ID, KEY), "platform");
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH, KEY), "game");

  m_repository->resetControllerValue("", ID, KEY);
  m_repository->resetControllerValue(CONTENT_HASH, ID, KEY);

  EXPECT_EQ(m_repository->getGlobalValue(KEY), "global");
  EXPECT_EQ(m_repository->getPlatformValue(ID, KEY), "platform");
  EXPECT_EQ(m_repository->getGameValue(CONTENT_HASH, KEY), "game");
}

TEST_F(SqliteSettingsRepositoryTest, ResetControllerValue_MissingRowReturnsTrue) {
  EXPECT_TRUE(m_repository->resetControllerValue("", 9, "never-set"));
  EXPECT_TRUE(m_repository->resetControllerValue("hash", 9, "never-set"));
}

TEST(SqliteSettingsRepositoryMigrationTest, Version1FileMigratesToTheLatestVersion) {
  const auto path = std::filesystem::temp_directory_path() / "fl-settings-migration-test.db";
  std::filesystem::remove(path);

  {
    SQLite::Database database(path.string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    database.exec(R"(
      CREATE TABLE global_settings (key TEXT NOT NULL, value TEXT NOT NULL, PRIMARY KEY (key));
      CREATE TABLE platform_settings (platform_id INTEGER NOT NULL, key TEXT NOT NULL, value TEXT NOT NULL,
                                      PRIMARY KEY (platform_id, key));
      CREATE TABLE game_settings (content_hash TEXT NOT NULL, platform_id INTEGER NOT NULL, key TEXT NOT NULL,
                                  value TEXT NOT NULL, PRIMARY KEY (content_hash, platform_id, key));
      CREATE TABLE core_options (core_name TEXT NOT NULL, key TEXT NOT NULL, label TEXT NOT NULL,
                                 description TEXT NOT NULL, default_value TEXT NOT NULL, values_json TEXT NOT NULL,
                                 category_key TEXT NOT NULL DEFAULT '', category_label TEXT NOT NULL DEFAULT '',
                                 position INTEGER NOT NULL, PRIMARY KEY (core_name, key));
      INSERT INTO global_settings (key, value) VALUES ('rewind-enabled', 'false');
      INSERT INTO game_settings (content_hash, platform_id, key, value) VALUES ('hash', -1, 'aspect-ratio', 'wide');
      PRAGMA user_version = 1;
    )");
  }

  {
    SqliteSettingsRepository repository(path.string());
    EXPECT_EQ(repository.getGlobalValue("rewind-enabled"), "false") << "the migration lost an existing row";
    EXPECT_EQ(repository.getGameValue("hash", "aspect-ratio"), "wide") << "the migration lost an existing row";
    EXPECT_TRUE(repository.setControllerValue("", 1, "rumble-strength", "40"));
  }

  {
    SqliteSettingsRepository reopened(path.string());
    EXPECT_EQ(reopened.getControllerValue("", 1, "rumble-strength"), "40") << "a controller value did not persist";
  }

  {
    SQLite::Database database(path.string(), SQLite::OPEN_READONLY);
    EXPECT_EQ(database.execAndGet("PRAGMA user_version").getInt(), 3);
    EXPECT_TRUE(database.tableExists("controller_settings"));
  }

  std::filesystem::remove(path);
}

class OldSettingsDatabaseTest : public testing::Test {
protected:
  const std::filesystem::path m_path =
      std::filesystem::temp_directory_path() /
      (std::string("fl_old_settings_") + testing::UnitTest::GetInstance()->current_test_info()->name() + ".db");

  void SetUp() override {
    std::filesystem::remove(m_path);
    run(R"(
      CREATE TABLE platform_settings (platform_id INTEGER NOT NULL, key TEXT NOT NULL, value TEXT NOT NULL,
                                      PRIMARY KEY (platform_id, key));
      CREATE TABLE game_settings (content_hash TEXT NOT NULL, platform_id INTEGER NOT NULL, key TEXT NOT NULL,
                                  value TEXT NOT NULL, PRIMARY KEY (content_hash, platform_id, key));
      CREATE TABLE game_setting_levels (content_hash TEXT NOT NULL, level INTEGER NOT NULL,
                                        PRIMARY KEY (content_hash));
    )");
  }

  void TearDown() override { std::filesystem::remove(m_path); }

  void run(const std::string &sql) const {
    SQLite::Database database(m_path.string(), SQLite::OPEN_READWRITE | SQLite::OPEN_CREATE);
    database.exec(sql);
  }

  std::optional<std::string> openAndRead(const std::string &contentHash, const std::string &key) const {
    SqliteSettingsRepository repository(m_path.string());
    return repository.getGameValue(contentHash, key);
  }
};

TEST_F(OldSettingsDatabaseTest, KeepsTheValuesOfAGameThatUsedItsOwnSettings) {
  run("INSERT INTO game_settings VALUES ('abc', 3, 'picture-mode', 'stretch');"
      "INSERT INTO game_setting_levels VALUES ('abc', 0);");

  EXPECT_EQ("stretch", openAndRead("abc", "picture-mode"));
}

TEST_F(OldSettingsDatabaseTest, DoesNotApplyTheValuesOfAGameThatFollowedItsPlatform) {
  run("INSERT INTO game_settings VALUES ('abc', 3, 'picture-mode', 'stretch');"
      "INSERT INTO game_setting_levels VALUES ('abc', 1);"
      "INSERT INTO game_settings VALUES ('def', 3, 'picture-mode', 'stretch');");

  EXPECT_FALSE(openAndRead("abc", "picture-mode").has_value());
  EXPECT_FALSE(openAndRead("def", "picture-mode").has_value());
}

TEST_F(OldSettingsDatabaseTest, KeepsEveryGameValueWhenNoLevelsWereRecorded) {
  run("DROP TABLE game_setting_levels;"
      "INSERT INTO game_settings VALUES ('abc', 3, 'picture-mode', 'stretch');");

  EXPECT_EQ("stretch", openAndRead("abc", "picture-mode"));
}

TEST_F(OldSettingsDatabaseTest, PrefersAValueTheNewAppAlreadySaved) {
  run("INSERT INTO game_settings VALUES ('abc', 3, 'picture-mode', 'stretch');"
      "INSERT INTO game_settings VALUES ('abc', -1, 'picture-mode', 'integer-scale');"
      "INSERT INTO game_setting_levels VALUES ('abc', 0);");

  EXPECT_EQ("integer-scale", openAndRead("abc", "picture-mode"));
}

}

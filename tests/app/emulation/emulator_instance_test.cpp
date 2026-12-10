#include "../../mocks/mock_library.hpp"
#include <firelight/event_dispatcher.hpp>
#include "library/sqlite_user_library.hpp"
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <db/sqlite_userdata_database.hpp>
#include <emulation/emulation_service.hpp>
#include <gmock/gmock-function-mocker.h>
#include <gtest/gtest.h>
#include <firelight/settings/settings_service.hpp>

namespace firelight::emulation {

class EmulatorInstanceTest : public testing::Test {
protected:
  std::unique_ptr<library::SqliteUserLibrary> m_library;
  std::unique_ptr<EmulationService> m_emulationService;
  std::unique_ptr<settings::SettingsService> m_settingsService;

  std::string m_testContentHash = "e26ee0d44e809351c8ce2d73c7400cdd";

  void SetUp() override {
    m_library = std::make_unique<library::SqliteUserLibrary>(":memory:", ".");
    m_settingsService = std::make_unique<settings::SettingsService>(
        *new settings::SqliteSettingsRepository(":memory:"));
    m_emulationService =
        std::make_unique<EmulationService>(*m_library, *m_settingsService);

    settings::SettingsService::setInstance(m_settingsService.get());
  }

  void TearDown() override {
    m_settingsService.reset();
    m_emulationService.reset();
    m_library.reset();
  }

  EmulatorInstance *loadTestGame() {
    library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                              .m_filePath = "test_resources/testrom.gba",
                              .m_fileMd5 = m_testContentHash,
                              .m_inArchive = false,
                              .m_platformId = 3,
                              .m_contentHash = m_testContentHash};
    m_library->create(info);

    const auto entry = m_library->getEntryWithContentHash(QString::fromStdString(m_testContentHash));
    m_emulationService->loadEntry(entry->id).get();

    return m_emulationService->getCurrentEmulatorInstance();
  }
};

TEST_F(EmulatorInstanceTest, UsesTheCatalogDefaultWhenNothingIsStored) {
  const auto instance = loadTestGame();
  ASSERT_NE(nullptr, instance);

  EXPECT_EQ(1, instance->getIntegerScale());
}

TEST_F(EmulatorInstanceTest, GlobalSettingChangeUpdatesInstance) {
  const auto instance = loadTestGame();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGlobalValue("picture-mode", "stretch");

  EXPECT_EQ("stretch", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, ResettingAGlobalValueFallsBackToTheCatalogDefault) {
  m_settingsService->setGlobalValue("picture-mode", "stretch");
  const auto instance = loadTestGame();
  ASSERT_NE(nullptr, instance);
  ASSERT_EQ("stretch", instance->getPictureMode());

  m_settingsService->resetGlobalValue("picture-mode");

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, GameSettingChangeUpdatesInstance) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = m_testContentHash,
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash = m_testContentHash};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry = m_library->getEntryWithContentHash(
      QString::fromStdString(m_testContentHash));
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "integer-scale");

  EXPECT_EQ("integer-scale", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, PlatformSettingChangeUpdatesInstance) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash =
                                "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry = m_library->getEntryWithContentHash(
      QString::fromStdString(m_testContentHash));
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());

  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());
  m_settingsService->setPlatformValue(3, "aspect-ratio", "pixel-perfect");

  EXPECT_EQ("pixel-perfect", instance->getAspectRatioMode());
}

// TEST_F(EmulatorInstanceTest, RewindSettingChangeUpdatesInstance) {
//   library::RomFileInfo info{.m_contentHash =
//   "e26ee0d44e809351c8ce2d73c7400cdd",
//                             .m_filePath = "test_resources/testrom.gba",
//                             .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
//                             .m_inArchive = false,
//                             .m_platformId = 3,
//                             .m_fileSizeBytes = 16777216};
//
//   m_library->createOrUpdate(info);
//   ASSERT_NE(info.m_id, -1);
//
//   auto entry =
//       m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
//   ASSERT_TRUE(entry.has_value());
//   ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());
//
//   auto instance = m_emulationService->getCurrentEmulatorInstance();
//   // Verify instance is not initialized
//   ASSERT_FALSE(instance->isInitialized());
//
//   // Check initial rewind enabled value (should be true by default)
//   EXPECT_TRUE(instance->isRewindEnabled());
//
//   // Change game rewind setting to false
//   m_settingsService->setGameValue("e26ee0d44e809351c8ce2d73c7400cdd",
//                                   "rewind-enabled", "false");
//
//   // Verify the instance received the update
//   EXPECT_FALSE(instance->isRewindEnabled());
//
//   // Change it back to true
//   m_settingsService->setGameValue("e26ee0d44e809351c8ce2d73c7400cdd",
//                                   "rewind-enabled", "true");
//
//   // Verify the instance updated again
//   EXPECT_TRUE(instance->isRewindEnabled());
// }

TEST_F(EmulatorInstanceTest, ResettingAGameValueFallsBackToThePlatformValue) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash =
                                "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());

  m_settingsService->setPlatformValue(3, "picture-mode", "stretch");
  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "integer-scale");

  EXPECT_EQ("integer-scale", instance->getPictureMode());

  m_settingsService->resetGameValue(m_testContentHash, "picture-mode");

  EXPECT_EQ("stretch", instance->getPictureMode());

  m_settingsService->resetPlatformValue(3, "picture-mode");

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, MultipleSettingsChangeSimultaneously) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash =
                                "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());
  m_settingsService->setGameValue("e26ee0d44e809351c8ce2d73c7400cdd",
                                  "picture-mode", "stretch");
  m_settingsService->setGameValue("e26ee0d44e809351c8ce2d73c7400cdd",
                                  "aspect-ratio", "pixel-perfect");
  m_settingsService->setGameValue("e26ee0d44e809351c8ce2d73c7400cdd",
                                  "rewind-enabled", "false");

  EXPECT_EQ("stretch", instance->getPictureMode());
  EXPECT_EQ("pixel-perfect", instance->getAspectRatioMode());
  // EXPECT_FALSE(instance->isRewindEnabled());
}

TEST_F(EmulatorInstanceTest, WrongContentHashIgnoresGameSettings) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash =
                                "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());

  m_settingsService->setGameValue("different_hash_456", "picture-mode",
                                  "integer-scale");

  // Instance should not be affected
  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, WrongPlatformIdIgnoresPlatformSettings) {
  library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                            .m_filePath = "test_resources/testrom.gba",
                            .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
                            .m_inArchive = false,
                            .m_platformId = 3,
                            .m_contentHash =
                                "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());
  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());

  auto instance = m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(instance->isInitialized());

  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());

  m_settingsService->setPlatformValue(999, "aspect-ratio", "pixel-perfect");

  // Instance should not be affected
  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());
}

} // namespace firelight::emulation

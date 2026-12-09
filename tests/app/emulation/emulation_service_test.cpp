#include "../../mocks/mock_library.hpp"
#include <firelight/event_dispatcher.hpp>
#include "library/sqlite_user_library.hpp"

#include <db/sqlite_userdata_database.hpp>
#include <emulation/emulation_service.hpp>
#include <gmock/gmock-function-mocker.h>
#include <gtest/gtest.h>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

namespace firelight::emulation {

class EmulationServiceTest : public testing::Test {
protected:
  std::unique_ptr<library::SqliteUserLibrary> m_library;
  std::unique_ptr<EmulationService> m_emulationService;
  std::unique_ptr<settings::SqliteSettingsRepository> m_settingsRepository;
  std::unique_ptr<settings::SettingsService> m_settingsService;
  settings::SettingsService *m_previousSettingsService = nullptr;

  std::string m_testContentHash = "e26ee0d44e809351c8ce2d73c7400cdd";

  void SetUp() override {
    m_library = std::make_unique<library::SqliteUserLibrary>(":memory:", ".");
    m_settingsRepository =
        std::make_unique<settings::SqliteSettingsRepository>(":memory:");
    m_settingsService =
        std::make_unique<settings::SettingsService>(*m_settingsRepository);
    m_previousSettingsService = settings::SettingsService::instance();
    settings::SettingsService::setInstance(m_settingsService.get());
    m_emulationService =
        std::make_unique<EmulationService>(*m_library, *m_settingsService);
  }

  void TearDown() override {
    m_emulationService.reset();
    settings::SettingsService::setInstance(m_previousSettingsService);
    m_settingsService.reset();
    m_settingsRepository.reset();
    m_library.reset();
  }
};

TEST_F(EmulationServiceTest, LoadWithNoEntryFails) {
  bool gameLoadFailedEventReceived = false;
  ScopedConnection loadFailedConnection =
      EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
          [&gameLoadFailedEventReceived](const GameLoadFailedEvent &event) {
            gameLoadFailedEventReceived = true;
          });

  library::SqliteUserLibrary library(":memory:", ".");
  EmulationService service(library, *m_settingsService);

  ASSERT_EQ(nullptr, service.loadEntry(1).get());
  ASSERT_TRUE(gameLoadFailedEventReceived);
}

TEST_F(EmulationServiceTest, LoadValidRomSucceeds) {
  bool gameLoadedEventReceived = false;
  ScopedConnection loadedConnection =
      EventDispatcher::instance().subscribe<GameLoadedEvent>(
          [&gameLoadedEventReceived](const GameLoadedEvent &event) {
            gameLoadedEventReceived = true;
          });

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
  ASSERT_TRUE(gameLoadedEventReceived);

  auto currentEmulatorInstance =
      m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(currentEmulatorInstance->isInitialized());
  ASSERT_EQ("e26ee0d44e809351c8ce2d73c7400cdd",
            currentEmulatorInstance->getContentHash());
  ASSERT_EQ(3, currentEmulatorInstance->getPlatformId());
}

TEST_F(EmulationServiceTest, LoadValidRomInZipSucceeds) {
  bool gameLoadedEventReceived = false;
  ScopedConnection loadedConnection =
      EventDispatcher::instance().subscribe<GameLoadedEvent>(
          [&gameLoadedEventReceived](const GameLoadedEvent &event) {
            gameLoadedEventReceived = true;
          });

  library::RomFileInfo info{
      .m_fileSizeBytes = 0,
      .m_filePath = "testrom.gba",
      .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
      .m_inArchive = true,
      .m_archivePathName = "test_resources/testrom.gba.zip",
      .m_platformId = 3,
      .m_contentHash = "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());

  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());
  ASSERT_TRUE(gameLoadedEventReceived);

  auto currentEmulatorInstance =
      m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(currentEmulatorInstance->isInitialized());
  ASSERT_EQ("e26ee0d44e809351c8ce2d73c7400cdd",
            currentEmulatorInstance->getContentHash());
  ASSERT_EQ(3, currentEmulatorInstance->getPlatformId());
}

TEST_F(EmulationServiceTest, LoadValidRomIn7ZSucceeds) {
  bool gameLoadedEventReceived = false;
  ScopedConnection loadedConnection =
      EventDispatcher::instance().subscribe<GameLoadedEvent>(
          [&gameLoadedEventReceived](const GameLoadedEvent &event) {
            gameLoadedEventReceived = true;
          });

  library::RomFileInfo info{
      .m_fileSizeBytes = 0,
      .m_filePath = "testrom.gba",
      .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
      .m_inArchive = true,
      .m_archivePathName = "test_resources/testrom.gba.7z",
      .m_platformId = 3,
      .m_contentHash = "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());

  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());
  ASSERT_TRUE(gameLoadedEventReceived);

  auto currentEmulatorInstance =
      m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(currentEmulatorInstance->isInitialized());
  ASSERT_EQ("e26ee0d44e809351c8ce2d73c7400cdd",
            currentEmulatorInstance->getContentHash());
  ASSERT_EQ(3, currentEmulatorInstance->getPlatformId());
}

TEST_F(EmulationServiceTest, LoadValidRomInTarSucceeds) {
  bool gameLoadedEventReceived = false;
  ScopedConnection loadedConnection =
      EventDispatcher::instance().subscribe<GameLoadedEvent>(
          [&gameLoadedEventReceived](const GameLoadedEvent &event) {
            gameLoadedEventReceived = true;
          });

  library::RomFileInfo info{
      .m_fileSizeBytes = 0,
      .m_filePath = "testrom.gba",
      .m_fileMd5 = "e26ee0d44e809351c8ce2d73c7400cdd",
      .m_inArchive = true,
      .m_archivePathName = "test_resources/testrom.gba.tar",
      .m_platformId = 3,
      .m_contentHash = "e26ee0d44e809351c8ce2d73c7400cdd"};

  m_library->create(info);
  ASSERT_NE(info.m_id, -1);

  auto entry =
      m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());

  ASSERT_NE(nullptr, m_emulationService->loadEntry(entry->id).get());
  ASSERT_TRUE(gameLoadedEventReceived);

  auto currentEmulatorInstance =
      m_emulationService->getCurrentEmulatorInstance();
  ASSERT_FALSE(currentEmulatorInstance->isInitialized());
  ASSERT_EQ("e26ee0d44e809351c8ce2d73c7400cdd",
            currentEmulatorInstance->getContentHash());
  ASSERT_EQ(3, currentEmulatorInstance->getPlatformId());
}

} // namespace firelight::emulation

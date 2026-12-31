#include "../../mocks/mock_library.hpp"
#include <firelight/event_dispatcher.hpp>
#include "library/sqlite_user_library.hpp"

#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <db/sqlite_userdata_database.hpp>
#include <emulation/emulation_service.hpp>
#include <gmock/gmock-function-mocker.h>
#include <gtest/gtest.h>
#include <library/rom_importer.hpp>
#include <map>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

namespace firelight::emulation {

namespace {
void writeZip(const std::string &path, const std::map<std::string, std::string> &files) {
  archive *zip = archive_write_new();
  archive_write_set_format_zip(zip);
  ASSERT_EQ(archive_write_open_filename(zip, path.c_str()), ARCHIVE_OK);

  for (const auto &[name, bytes] : files) {
    archive_entry *entry = archive_entry_new();
    archive_entry_set_pathname(entry, name.c_str());
    archive_entry_set_size(entry, static_cast<la_int64_t>(bytes.size()));
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_write_header(zip, entry);
    archive_write_data(zip, bytes.data(), bytes.size());
    archive_entry_free(entry);
  }

  archive_write_close(zip);
  archive_write_free(zip);
}
} // namespace

class EmulationServiceTest : public testing::Test {
protected:
  std::unique_ptr<library::SqliteUserLibrary> m_library;
  std::unique_ptr<EmulationService> m_emulationService;
  std::unique_ptr<settings::SettingsService> m_settingsService;

  std::string m_testContentHash = "e26ee0d44e809351c8ce2d73c7400cdd";

  void SetUp() override {
    m_library = std::make_unique<library::SqliteUserLibrary>(":memory:", ".");
    m_settingsService = std::make_unique<settings::SettingsService>(
        *new settings::SqliteSettingsRepository(":memory:"));
    settings::SettingsService::setInstance(m_settingsService.get());
    m_emulationService =
        std::make_unique<EmulationService>(*m_library, *m_settingsService);
  }

  void TearDown() override {
    m_settingsService.reset();
    m_emulationService.reset();
    m_library.reset();
  }

  int createTestEntry(const std::string &path = "test_resources/testrom.gba", const int platformId = 3) {
    library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                              .m_filePath = path,
                              .m_fileMd5 = m_testContentHash,
                              .m_inArchive = false,
                              .m_platformId = platformId,
                              .m_contentHash = m_testContentHash};
    m_library->create(info);

    const auto entry = m_library->getEntryWithContentHash(QString::fromStdString(m_testContentHash));
    return entry.has_value() ? entry->id : -1;
  }

  int loadTestRom() {
    const auto entryId = createTestEntry();

    if (entryId < 0 || m_emulationService->loadEntry(entryId).get() == nullptr) {
      return -1;
    }

    return entryId;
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

TEST_F(EmulationServiceTest, LoadWithMissingContentPathFails) {
  std::vector<std::string> reasons;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
      [&reasons](const GameLoadFailedEvent &event) { reasons.push_back(event.reason); });

  const auto entryId = createTestEntry("test_resources/does_not_exist.gba");
  ASSERT_GE(entryId, 0);

  ASSERT_EQ(nullptr, m_emulationService->loadEntry(entryId).get());
  ASSERT_EQ((std::vector<std::string>{"The file for this game is not where the library expects it."}), reasons);
  ASSERT_FALSE(m_emulationService->isGameRunning());
}

TEST_F(EmulationServiceTest, LoadWithNoCoreForThePlatformFails) {
  std::vector<std::string> reasons;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
      [&reasons](const GameLoadFailedEvent &event) { reasons.push_back(event.reason); });

  const auto entryId = createTestEntry("test_resources/testrom.gba", 9999);
  ASSERT_GE(entryId, 0);

  ASSERT_EQ(nullptr, m_emulationService->loadEntry(entryId).get());
  ASSERT_EQ((std::vector<std::string>{"The emulator core for this system could not be started."}), reasons);
  ASSERT_FALSE(m_emulationService->isGameRunning());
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

TEST_F(EmulationServiceTest, ACommandWithNoGameRunningIsRefused) {
  EXPECT_FALSE(m_emulationService->submitToCurrentEmulator({.type = EmulatorCommandType::ResetGame}));
}

TEST_F(EmulationServiceTest, SuspendWithNoGameIsIgnored) {
  int suspendedEvents = 0;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameSuspendedChangedEvent>(
      [&suspendedEvents](const GameSuspendedChangedEvent &) { ++suspendedEvents; });

  m_emulationService->suspend();

  ASSERT_FALSE(m_emulationService->isSuspended());
  ASSERT_EQ(0, suspendedEvents);
}

TEST_F(EmulationServiceTest, SuspendPublishesOnce) {
  std::vector<bool> published;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameSuspendedChangedEvent>(
      [&published](const GameSuspendedChangedEvent &event) { published.push_back(event.suspended); });

  ASSERT_GE(loadTestRom(), 0);
  ASSERT_FALSE(m_emulationService->isSuspended());

  m_emulationService->suspend();
  m_emulationService->suspend();

  ASSERT_TRUE(m_emulationService->isSuspended());
  ASSERT_EQ(std::vector<bool>{true}, published);
}

TEST_F(EmulationServiceTest, ResumePublishesFalse) {
  std::vector<bool> published;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameSuspendedChangedEvent>(
      [&published](const GameSuspendedChangedEvent &event) { published.push_back(event.suspended); });

  ASSERT_GE(loadTestRom(), 0);
  m_emulationService->suspend();
  m_emulationService->resume();
  m_emulationService->resume();

  ASSERT_FALSE(m_emulationService->isSuspended());
  ASSERT_EQ((std::vector{true, false}), published);
}

TEST_F(EmulationServiceTest, StopClearsSuspension) {
  std::vector<std::string> order;
  ScopedConnection suspendedConnection = EventDispatcher::instance().subscribe<GameSuspendedChangedEvent>(
      [&order](const GameSuspendedChangedEvent &event) { order.push_back(event.suspended ? "suspended" : "resumed"); });
  ScopedConnection stoppedConnection = EventDispatcher::instance().subscribe<EmulationStoppedEvent>(
      [&order](const EmulationStoppedEvent &) { order.push_back("stopped"); });

  ASSERT_GE(loadTestRom(), 0);
  m_emulationService->suspend();
  m_emulationService->stopEmulation();

  ASSERT_FALSE(m_emulationService->isSuspended());
  ASSERT_EQ((std::vector<std::string>{"suspended", "resumed", "stopped"}), order);
}

TEST_F(EmulationServiceTest, RelaunchStartsUnsuspended) {
  std::vector<bool> published;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameSuspendedChangedEvent>(
      [&published](const GameSuspendedChangedEvent &event) { published.push_back(event.suspended); });

  const auto entryId = loadTestRom();
  ASSERT_GE(entryId, 0);
  m_emulationService->suspend();

  ASSERT_NE(nullptr, m_emulationService->loadEntry(entryId).get());

  ASSERT_FALSE(m_emulationService->isSuspended());
  ASSERT_EQ((std::vector{true, false}), published);
}

TEST_F(EmulationServiceTest, LoadFileAddsAnUnknownFileAndUsesTheGivenSlot) {
  const auto *instance = m_emulationService->loadFile("test_resources/testrom.gba", {.saveSlot = 3}).get();

  ASSERT_NE(nullptr, instance);
  ASSERT_EQ("e26ee0d44e809351c8ce2d73c7400cdd", instance->getContentHash());
  ASSERT_EQ(3, instance->getSaveSlotNumber());

  const auto entry = m_library->getEntryWithContentHash("e26ee0d44e809351c8ce2d73c7400cdd");
  ASSERT_TRUE(entry.has_value());
  ASSERT_EQ(1, entry->activeSaveSlot);
}

TEST_F(EmulationServiceTest, LoadFileWithoutASlotUsesTheActiveOne) {
  const auto *instance = m_emulationService->loadFile("test_resources/testrom.gba.zip").get();

  ASSERT_NE(nullptr, instance);
  ASSERT_EQ(1, instance->getSaveSlotNumber());
}

TEST_F(EmulationServiceTest, LoadFileSaysWhyItFailed) {
  std::vector<std::string> reasons;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
      [&reasons](const GameLoadFailedEvent &event) { reasons.push_back(event.reason); });

  ASSERT_EQ(nullptr, m_emulationService->loadFile("test_resources/nope.gba").get());
  ASSERT_EQ(nullptr, m_emulationService->loadFile("test_resources/test-content.db").get());

  ASSERT_EQ((std::vector<std::string>{"Could not find \"nope.gba\".",
                                      "\"test-content.db\" is not a type of file Firelight can play."}),
            reasons);
}

TEST_F(EmulationServiceTest, LoadFileCountsGamesInAnArchiveThatTheLibraryRefuses) {
  std::vector<std::string> reasons;
  ScopedConnection connection = EventDispatcher::instance().subscribe<GameLoadFailedEvent>(
      [&reasons](const GameLoadFailedEvent &event) { reasons.push_back(event.reason); });
  const QTemporaryDir dir;
  const auto known = dir.filePath("known.zip");
  const auto two = dir.filePath("two.zip");
  writeZip(known.toStdString(), {{"one.gb", std::string(1024, 'a')}});
  writeZip(two.toStdString(), {{"one.gb", std::string(1024, 'b')}, {"two.gb", std::string(1024, 'c')}});
  library::RomImporter(*m_library).importArchive(QFileInfo(known), library::KnownFiles::Rehash);

  ASSERT_EQ(nullptr, m_emulationService->loadFile(two.toStdString()).get());

  ASSERT_EQ((std::vector<std::string>{"\"two.zip\" has more than one game in it."}), reasons);
}

TEST_F(EmulationServiceTest, StoppingBeforeTheCoreRunsSaysTheGameNeverStarted) {
  auto gameStarted = true;
  ScopedConnection connection = EventDispatcher::instance().subscribe<EmulationStoppedEvent>(
      [&gameStarted](const EmulationStoppedEvent &event) { gameStarted = event.gameStarted; });

  ASSERT_GE(loadTestRom(), 0);
  m_emulationService->stopEmulation();

  ASSERT_FALSE(gameStarted);
}

} // namespace firelight::emulation

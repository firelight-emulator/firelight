#include "../../mocks/mock_library.hpp"
#include "library/sqlite_user_library.hpp"
#include <firelight/event_dispatcher.hpp>

#include <db/sqlite_userdata_database.hpp>
#include <emulation/emulation_service.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>
#include <gmock/gmock-function-mocker.h>
#include <gtest/gtest.h>

namespace firelight::emulation {

// Settings resolve game -> platform -> global -> catalog default. The catalog
// is loaded once for the whole test binary (tests/main.cpp)
class EmulatorInstanceTest : public testing::Test {
protected:
  std::unique_ptr<library::SqliteUserLibrary> m_library;
  std::unique_ptr<settings::SqliteSettingsRepository> m_settingsRepository;
  std::unique_ptr<settings::SettingsService> m_settingsService;
  std::unique_ptr<EmulationService> m_emulationService;
  settings::SettingsService *m_previousSettingsService = nullptr;

  std::string m_testContentHash = "e26ee0d44e809351c8ce2d73c7400cdd";
  static constexpr int kPlatformId = 3;

  void SetUp() override {
    m_library = std::make_unique<library::SqliteUserLibrary>(":memory:", ".");
    m_settingsRepository =
        std::make_unique<settings::SqliteSettingsRepository>(":memory:");
    m_settingsService =
        std::make_unique<settings::SettingsService>(*m_settingsRepository);
    m_emulationService =
        std::make_unique<EmulationService>(*m_library, *m_settingsService);

    m_previousSettingsService = settings::SettingsService::instance();
    settings::SettingsService::setInstance(m_settingsService.get());
  }

  void TearDown() override {
    m_emulationService.reset();
    settings::SettingsService::setInstance(m_previousSettingsService);
    m_settingsService.reset();
    m_settingsRepository.reset();
    m_library.reset();
  }

  // Loads the test ROM and returns its (uninitialized) instance
  EmulatorInstance *loadTestRom() {
    library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                              .m_filePath = "test_resources/testrom.gba",
                              .m_fileMd5 = m_testContentHash,
                              .m_inArchive = false,
                              .m_platformId = kPlatformId,
                              .m_contentHash = m_testContentHash};

    m_library->create(info);
    EXPECT_NE(info.m_id, -1);

    const auto entry = m_library->getEntryWithContentHash(
        QString::fromStdString(m_testContentHash));
    EXPECT_TRUE(entry.has_value());
    if (!entry.has_value() ||
        m_emulationService->loadEntry(entry->id).get() == nullptr) {
      return nullptr;
    }

    auto instance = m_emulationService->getCurrentEmulatorInstance();
    EXPECT_NE(nullptr, instance);
    if (instance) {
      EXPECT_FALSE(instance->isInitialized());
    }
    return instance;
  }
};

TEST_F(EmulatorInstanceTest, UsesCatalogDefaultsWhenNothingIsStored) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());
  EXPECT_EQ(0, instance->getIntegerScale());
  EXPECT_TRUE(instance->isRewindEnabled());
}

TEST_F(EmulatorInstanceTest, GameSettingChangeUpdatesInstance) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "integer-scale");

  EXPECT_EQ("integer-scale", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, PlatformSettingChangeUpdatesInstance) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setPlatformValue(kPlatformId, "aspect-ratio",
                                      "pixel-perfect");

  EXPECT_EQ("pixel-perfect", instance->getAspectRatioMode());
}

TEST_F(EmulatorInstanceTest, GlobalSettingChangeUpdatesInstance) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGlobalValue("integer-scale", "3");
  EXPECT_EQ(3, instance->getIntegerScale());

  m_settingsService->resetGlobalValue("integer-scale");
  EXPECT_EQ(0, instance->getIntegerScale());
}

TEST_F(EmulatorInstanceTest, GameValueShadowsPlatformValue) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "integer-scale");
  m_settingsService->setPlatformValue(kPlatformId, "picture-mode", "stretch");

  EXPECT_EQ("integer-scale", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, ResettingGameValueFallsBackToPlatform) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setPlatformValue(kPlatformId, "picture-mode", "stretch");
  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "integer-scale");
  ASSERT_EQ("integer-scale", instance->getPictureMode());

  m_settingsService->resetGameValue(m_testContentHash, "picture-mode");

  EXPECT_EQ("stretch", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, ResettingPlatformValueFallsBackToCatalogDefault) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setPlatformValue(kPlatformId, "aspect-ratio",
                                      "pixel-perfect");
  ASSERT_EQ("pixel-perfect", instance->getAspectRatioMode());

  m_settingsService->resetPlatformValue(kPlatformId, "aspect-ratio");

  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());
}

TEST_F(EmulatorInstanceTest, MultipleSettingsChangeSimultaneously) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGameValue(m_testContentHash, "picture-mode",
                                  "stretch");
  m_settingsService->setGameValue(m_testContentHash, "aspect-ratio",
                                  "pixel-perfect");
  m_settingsService->setGameValue(m_testContentHash, "integer-scale", "2");

  EXPECT_EQ("stretch", instance->getPictureMode());
  EXPECT_EQ("pixel-perfect", instance->getAspectRatioMode());
  EXPECT_EQ(2, instance->getIntegerScale());
}

TEST_F(EmulatorInstanceTest, NonNumericIntegerScaleFallsBackToAuto) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGameValue(m_testContentHash, "integer-scale", "4");
  ASSERT_EQ(4, instance->getIntegerScale());

  m_settingsService->setGameValue(m_testContentHash, "integer-scale", "big");

  EXPECT_EQ(0, instance->getIntegerScale());
}

TEST_F(EmulatorInstanceTest, WrongContentHashIgnoresGameSettings) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setGameValue("different_hash_456", "picture-mode",
                                  "integer-scale");

  EXPECT_EQ("aspect-ratio-fill", instance->getPictureMode());
}

TEST_F(EmulatorInstanceTest, WrongPlatformIdIgnoresPlatformSettings) {
  const auto instance = loadTestRom();
  ASSERT_NE(nullptr, instance);

  m_settingsService->setPlatformValue(999, "aspect-ratio", "pixel-perfect");

  EXPECT_EQ("emulator-corrected", instance->getAspectRatioMode());
}

} // namespace firelight::emulation

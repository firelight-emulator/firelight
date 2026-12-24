#include "gui/qt_emulation_service_proxy.hpp"

#include "library/sqlite_user_library.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <QSignalSpy>
#include <gtest/gtest.h>
#include <string>
#include <thread>
#include <vector>

namespace firelight::gui {

class QtEmulationServiceProxyTest : public testing::Test {
protected:
  void SetUp() override {
    settings::SettingsService::setInstance(&settings);
    emulation::EmulationService::setInstance(&service);
  }

  void TearDown() override {
    emulation::EmulationService::setInstance(nullptr);
    settings::SettingsService::setInstance(nullptr);
  }

  emulation::EmulatorInstance *loadTestRom() {
    const std::string hash = "e26ee0d44e809351c8ce2d73c7400cdd";
    library::RomFileInfo info{.m_fileSizeBytes = 16777216,
                              .m_filePath = "test_resources/testrom.gba",
                              .m_fileMd5 = hash,
                              .m_inArchive = false,
                              .m_platformId = 3,
                              .m_contentHash = hash};
    library.create(info);

    const auto entry = library.getEntryWithContentHash(QString::fromStdString(hash));
    return entry.has_value() ? service.loadEntry(entry->id).get() : nullptr;
  }

  settings::SqliteSettingsRepository repository{":memory:"};
  settings::SettingsService settings{repository};
  library::SqliteUserLibrary library{":memory:", "."};
  emulation::EmulationService service{library, settings};
};

TEST_F(QtEmulationServiceProxyTest, SuspendingAndResumingChangesTheProperty) {
  QtEmulationServiceProxy proxy;
  const QSignalSpy changed(&proxy, &QtEmulationServiceProxy::suspendedChanged);
  ASSERT_NE(loadTestRom(), nullptr);

  proxy.suspend();
  EXPECT_TRUE(proxy.isSuspended());
  EXPECT_EQ(changed.count(), 1);

  proxy.resume();
  EXPECT_FALSE(proxy.isSuspended());
  EXPECT_EQ(changed.count(), 2);
}

TEST_F(QtEmulationServiceProxyTest, AFailedLaunchSaysItStartedAndThenWhyItFailed) {
  QtEmulationServiceProxy proxy;
  const QSignalSpy started(&proxy, &QtEmulationServiceProxy::gameLoadStarted);
  QSignalSpy failed(&proxy, &QtEmulationServiceProxy::gameLoadFailed);

  proxy.loadEntry(12345);

  EXPECT_EQ(started.count(), 1);
  ASSERT_TRUE(failed.wait());
  EXPECT_EQ(failed[0], (QVariantList{"That game is not in the library any more."}));
}

TEST_F(QtEmulationServiceProxyTest, OpeningTheRewindMenuAsksTheRunningGameForItsPoints) {
  QtEmulationServiceProxy proxy;
  auto *instance = loadTestRom();
  ASSERT_NE(instance, nullptr);
  std::vector<emulation::EmulatorCommandType> commands;
  instance->setCommandSink(
      [&commands](const emulation::EmulatorCommand &command) { commands.push_back(command.type); });

  proxy.openRewindMenu();
  instance->drainCommands();

  EXPECT_EQ(commands, std::vector{emulation::EmulatorCommandType::EmitRewindPoints});
}

TEST_F(QtEmulationServiceProxyTest, UndoIsCheckedAgainWhenItChangesAndWhenTheGameStops) {
  const QtEmulationServiceProxy proxy;
  QSignalSpy changed(&proxy, &QtEmulationServiceProxy::canUndoLoadSuspendPointChanged);

  std::thread([] {
    EventDispatcher::instance().publish(emulation::UndoLoadSuspendPointChangedEvent{.available = true});
  }).join();
  ASSERT_TRUE(changed.wait());
  EXPECT_EQ(changed.count(), 1);

  service.stopEmulation();
  EXPECT_EQ(changed.count(), 2);
}

} // namespace firelight::gui

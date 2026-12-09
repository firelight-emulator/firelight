// TODO: NEEDS REVIEW
#include "../libs/firelight/saves/src/firelight/saves/save_manager_impl.hpp"
#include "../libs/firelight/saves/src/firelight/saves/sqlite_save_database.hpp"
#include "settings/sqlite_settings_repository.hpp"

#include <QApplication>
#include <QTest>
#include <QtQuickTest>
#include <db/sqlite_userdata_database.hpp>
#include <filesystem>
#include <gtest/gtest.h>
#include <manager_accessor.hpp>
#include <service_accessor.hpp>
#include <settings/settings_service.hpp>
#include <settings/sqlite_settings_repository.hpp>

int main(int argc, char **argv) {
  QApplication app(argc, argv);

  firelight::db::SqliteUserdataDatabase userdata(":memory:");

  firelight::saves::SqliteSaveDatabase saveDatabase(":memory:");
  firelight::saves::SaveManager saveManager(std::filesystem::temp_directory_path().string(), saveDatabase);
  firelight::ServiceAccessor::setSaveManager(&saveManager);

  firelight::settings::SqliteSettingsRepository settings(":memory:");
  auto settingsService =
      std::make_shared<firelight::settings::SettingsService>(settings);
  firelight::settings::SettingsService::setInstance(settingsService.get());

  auto emulatorConfigManager =
      std::make_shared<EmulatorConfigManager>(userdata);
  firelight::ManagerAccessor::setEmulatorConfigManager(emulatorConfigManager);

  ::testing::InitGoogleTest(&argc, argv);
  auto result = RUN_ALL_TESTS();
  //
  // QQuickView view;
  // view.setSource(QUrl("qrc:/tests.qml"));
  // view.show();

  // Enter the Qt event loop to run QML tests
  // QApplication::exec();
  // QUICK_TEST_MAIN(example);

  return result;
}

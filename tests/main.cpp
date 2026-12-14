#include "../libs/firelight/saves/src/firelight/saves/save_manager_impl.hpp"
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <QtQuickTest>
#include <chrono>
#include <db/sqlite_userdata_database.hpp>
#include <filesystem>
#include <gtest/gtest.h>
#include <gui/focus_info.hpp>
#include <manager_accessor.hpp>
#include <service_accessor.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>

int main(int argc, char **argv) {
  QApplication app(argc, argv);

  firelight::db::SqliteUserdataDatabase userdata(":memory:");

  const auto saveDirectory = std::filesystem::temp_directory_path() /
                             ("fl_test_saves_" + std::to_string(QCoreApplication::applicationPid()) + "_" +
                              std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()));
  create_directories(saveDirectory);
  firelight::saves::SaveManager saveManager(saveDirectory.string());
  firelight::ServiceAccessor::setSaveManager(&saveManager);

  firelight::settings::SqliteSettingsRepository settings(":memory:");
  const auto settingsService =
      std::make_shared<firelight::settings::SettingsService>(settings);
  firelight::settings::SettingsService::setInstance(settingsService.get());

  if (!firelight::settings::SettingsCatalog::instance().loadFromDirectory(FL_SETTINGS_CATALOG_DIR)) {
    return 1;
  }

  qmlRegisterType<firelight::gui::FocusAction>("Firelight", 1, 0, "FLAction");
  qmlRegisterType<firelight::gui::FocusInfo>("Firelight", 1, 0, "FLFocus");

  ::testing::InitGoogleTest(&argc, argv);
  const auto result = RUN_ALL_TESTS();

  std::error_code ec;
  remove_all(saveDirectory, ec);
  //
  // QQuickView view;
  // view.setSource(QUrl("qrc:/tests.qml"));
  // view.show();

  // Enter the Qt event loop to run QML tests
  // QApplication::exec();
  // QUICK_TEST_MAIN(example);

  return result;
}

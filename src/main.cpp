#define SDL_MAIN_HANDLED

#include "app/achievements/gui/retro_achievements_game_item.hpp"
#include "app/audio/SfxPlayer.hpp"
#include "app/audio/ui_sound_player.hpp"
#include "app/db/sqlite_userdata_database.hpp"
#include "app/emulation/shortcut_actions.hpp"
#include "app/emulation/shortcut_dispatcher.hpp"
#include "app/emulator_item.hpp"
#include "app/firelight_application.hpp"
#include "app/input/gui/controller_list_model.hpp"
#include "app/input/gui/gamepad_status_item.hpp"
#include "app/library/gui/content_directory_model.hpp"
#include "app/library/gui/entry_list_model.hpp"
#include "app/library/gui/entry_sort_filter_list_model.hpp"
#include "app/library/gui/library_entry_item.hpp"
#include "app/library/gui/library_path_model.hpp"
#include "app/library/gui/playlist_item_model.hpp"
#include "app/library/library_scanner2.hpp"
#include "app/library/sqlite_user_library.hpp"
#include "app/mods/SqliteModRepository.h"
#include "app/mods/gui/ModInfoItem.hpp"
#include "app/saves/gui/suspend_points_item.hpp"
#include "cli/cli_app.hpp"
#include "cli/data_dirs.hpp"
#include "cli/launch_verifier.hpp"
#include "cli/startup_options.hpp"
#include "gui/EventEmitter.h"
#include "gui/eventhandlers/input_method_detection_handler.hpp"
#include "gui/eventhandlers/window_resize_handler.hpp"
#include "gui/eventhandlers/windows_frame_filter.hpp"
#include "gui/filesystem_utils.hpp"
#include "gui/focus/focus_navigator.hpp"
#include "gui/focus_info.hpp"
#include "gui/game_image_provider.hpp"
#include "gui/gamepad_profile_item.hpp"
#include "gui/image_utils.hpp"
#include "gui/models/emulation_settings_model.hpp"
#include "gui/models/game_activity_list_model.hpp"
#include "gui/models/setting_binding.hpp"
#include "gui/models/shop/shop_item_model.hpp"
#include "gui/platform_list_model.hpp"
#include "gui/qt_achievement_service_proxy.hpp"
#include "gui/qt_emulation_service_proxy.hpp"
#include "gui/qt_input_service_proxy.hpp"
#include "gui/qt_save_manager_proxy.hpp"
#include "gui/router.hpp"
#include "gui/shortcuts_model.hpp"
#include "network_cache.hpp"
#include "qt_credential_store.hpp"

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/activity/sqlite_activity_log.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/keyboard_input_handler.hpp>
#include <firelight/input/sdl_devices.hpp>
#include <firelight/input/shortcut_registry.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/settings/setting_watcher.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <QApplication>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkInformation>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQmlNetworkAccessManagerFactory>
#include <QQuickWindow>
#include <QWindow>
#include <QtConcurrent>
#include <QtQml/QQmlExtensionPlugin>
#include <cpr_http_client.hpp>
#include <csignal>
#include <cstdlib>
#include <filesystem>
#include <input/controller_settings_applier.hpp>
#include <input/gui/input_mappings_model.hpp>
#include <input/input_settings_applier.hpp>
#include <input/session_input.hpp>
#include <libs/firelight/saves/src/firelight/saves/save_manager_impl.hpp>
#include <saves/gui/save_files_item.hpp>
#include <spdlog/spdlog.h>
#include <unistd.h>

Q_IMPORT_QML_PLUGIN(QMLFirelightOldPlugin)

constexpr int EXIT_ROOT_OBJECT_FAILED = 3;
constexpr int EXIT_LAUNCH_FAILED = 7;

int main(int argc, char *argv[]) {
  // SDL_setenv("QT_QUICK_FLICKABLE_WHEEL_DECELERATION", "5000", true);

  std::set_terminate([]() {
    spdlog::error("Terminating due to an unhandled exception");
    std::abort();
  });

  if (auto debug = std::getenv("FL_DEBUG"); debug != nullptr) {
    spdlog::set_level(spdlog::level::debug);
  } else {
    spdlog::set_level(spdlog::level::info);
  }

  QApplication::setOrganizationDomain("firelight-emulator.com");
  QApplication::setDesktopFileName("firelight");
  QApplication::setApplicationName("Firelight");
  QApplication::setApplicationVersion(QStringLiteral(FL_VERSION));

  QSettings::setDefaultFormat(QSettings::Format::IniFormat);

  const auto cliOptions = firelight::cli::parseCli(argc, argv);
  if (cliOptions.action == firelight::cli::CliAction::Exit) {
    return cliOptions.exitCode;
  }

  if (cliOptions.verbose) {
    spdlog::set_level(spdlog::level::debug);
  }

  // QApplication::setAttribute(Qt::AA_UseDesktopOpenGL);
  // QSurfaceFormat format;
  // format.setProfile(QSurfaceFormat::OpenGLContextProfile::CompatibilityProfile);
  // format.setVersion(4, 1);
  // QSurfaceFormat::setDefaultFormat(format);

  QSurfaceFormat format;
  format.setSwapInterval(0);
  QSurfaceFormat::setDefaultFormat(format);

  firelight::FirelightApplication app(argc, argv);

  std::signal(SIGINT, [](int signal) { QApplication::quit(); });

  const auto dataDirs = resolveDataDirs(cliOptions);
  const auto &defaultAppDataPathString = dataDirs.appDataPath;
  const auto &savesPath = dataDirs.savesPath;
  const auto &romsPath = dataDirs.romsPath;

  QFileInfo savesDirInfo(savesPath);
  if (!savesDirInfo.exists() && QDir().mkpath(savesPath)) {
    spdlog::info("Created saves directory at {}", savesPath.toStdString());
  }

  QFileInfo romsDirInfo(romsPath);
  if (!romsDirInfo.exists() && QDir().mkpath(romsPath)) {
    spdlog::info("Created roms directory at {}", romsPath.toStdString());
  }

  QSettings::setPath(QSettings::Format::IniFormat, QSettings::Scope::UserScope,
                     defaultAppDataPathString);
  // TODO:
  //  Roms

  // images
  // auto cachePath =
  //     QStandardPaths::writableLocation(QStandardPaths::CacheLocation);
  // "C:/Users/<USER>/AppData/Local/Firelight/cache/"

  // auto patchesDir = appDataDir / "patches";

  // If missing system directory, throw an error
  // TODO

  // **** Make sure all directories are good ****

  QDir baseDir(defaultAppDataPathString);
  if (!QDir().mkpath(dataDirs.coreSystemPath)) {
    spdlog::warn("Unable to createOrUpdate core-system directory");
  }

  firelight::ManagerAccessor::setCoreSystemDirectory(dataDirs.coreSystemPath.toStdString());

  firelight::input::SqliteControllerRepository controllerRepository(
      baseDir.filePath("controllers.db").toStdString());

  const auto shortcutsPath =
      (QCoreApplication::applicationDirPath() + "/system/shortcuts.json")
          .toStdString();
  auto &shortcutRegistry = firelight::input::ShortcutRegistry::instance();
  if (!shortcutRegistry.loadFromFile(shortcutsPath)) {
    spdlog::error("Could not load the shortcut catalog from {}; no hotkeys "
                  "will work",
                  shortcutsPath);
  }
  for (const auto &problem : shortcutRegistry.validate()) {
    spdlog::warn("Shortcut catalog: {}", problem);
  }

  firelight::controls::SessionPortSetupSource portSetupSource;
  firelight::controls::LayoutRegistry layoutRegistry(firelight::platforms::controllerTypes());
  firelight::input::InputServiceImpl inputService(layoutRegistry, portSetupSource, controllerRepository);
  firelight::input::SessionInput sessionInput(portSetupSource, inputService, inputService);
  const auto mappingsPath = (QCoreApplication::applicationDirPath() + "/system/gamecontrollerdb.txt").toStdString();
  firelight::input::SdlDevices sdlDevices(inputService, mappingsPath);

  firelight::ServiceAccessor::setInputService(&inputService);
  firelight::ServiceAccessor::setControllerFeedback(&inputService);
  firelight::ServiceAccessor::setControllerInput(&inputService);
  firelight::ServiceAccessor::setPortSetupSource(&portSetupSource);
  firelight::ServiceAccessor::setLayoutRegistry(&layoutRegistry);

  QQuickWindow::setGraphicsApi(QSGRendererInterface::OpenGL);

  firelight::db::SqliteUserdataDatabase userdata_database(
      defaultAppDataPathString + "/userdata.db");
  firelight::ManagerAccessor::setUserdataManager(&userdata_database);

  firelight::activity::SqliteActivityLog activityLog((defaultAppDataPathString +
                                                     "/activity.db").toStdString());
  firelight::ManagerAccessor::setActivityLog(&activityLog);

  auto gameImageProvider = new firelight::gui::GameImageProvider();
  firelight::ServiceAccessor::setGameImageProvider(gameImageProvider);

  QSettings savesSettings;
  const auto saveDirectory = savesSettings.value("Saves/SaveDirectory", savesPath).toString().toStdString();
  firelight::saves::SaveManager saveManager(saveDirectory);
  firelight::ServiceAccessor::setSaveManager(&saveManager);

  firelight::gui::QtSaveManagerProxy saveManagerProxy(saveManager);



  firelight::library::SqliteUserLibrary userLibrary(
      defaultAppDataPathString + "/library.db", romsPath);

  //   if (userLibrary.getWatchedDirectories().empty()) {
  //     firelight::library::WatchedDirectory dir{
  //       .path = QString::fromStdString(canonical(romsDir).string())
  //     };
  //
  //     userLibrary.addWatchedDirectory(dir);
  //   }

  firelight::ManagerAccessor::setUserLibrary(&userLibrary);

  firelight::library::LibraryScanner2 libScanner2(userLibrary);
  libScanner2.setScanningSuspended(!cliOptions.romPath.empty());
  libScanner2.scanAll();

  const auto resumeScanning = [&] {
    if (!cliOptions.exitOnClose) {
      libScanner2.setScanningSuspended(false);
    }
  };
  const auto scanSuspendConnection = EventDispatcher::instance().subscribe<firelight::emulation::EmulationStartedEvent>(
      [&](const firelight::emulation::EmulationStartedEvent &) { libScanner2.setScanningSuspended(true); });
  const auto scanResumeConnection = EventDispatcher::instance().subscribe<firelight::emulation::EmulationStoppedEvent>(
      [&](const firelight::emulation::EmulationStoppedEvent &) { resumeScanning(); });
  const auto scanResumeAfterFailureConnection =
      EventDispatcher::instance().subscribe<firelight::emulation::GameLoadFailedEvent>(
          [&](const firelight::emulation::GameLoadFailedEvent &) { resumeScanning(); });

  QObject::connect(
      &userLibrary,
      &firelight::library::SqliteUserLibrary::watchedDirectoryAdded,
      [&](int id, const QString &path) {
        libScanner2.watchPath(path);
        libScanner2.scanAll();
      });

  QObject::connect(
      &userLibrary,
      &firelight::library::SqliteUserLibrary::watchedDirectoryUpdated,
      [&](int id, const QString &oldPath, const QString &newPath) {
        libScanner2.removePath(oldPath);
        libScanner2.watchPath(newPath);
        libScanner2.scanAll();
      });

  QObject::connect(
      &userLibrary,
      &firelight::library::SqliteUserLibrary::watchedDirectoryRemoved,
      [&](int id, const QString &path) {
        libScanner2.removePath(path);
        libScanner2.scanAll();
      });

  firelight::CprHttpClient httpClient;

  const auto achievementsDbPath = (defaultAppDataPathString + "/achievements.db").toStdString();
  firelight::achievements::QtCredentialStore credentialStore;

  firelight::achievements::ServiceConfig config{
    .databasePath = achievementsDbPath,
    .httpClient = httpClient,
    .credentialStore = credentialStore,
    .progressInterval = std::chrono::milliseconds(5000)
  };

  std::unique_ptr<firelight::achievements::IAchievementService> achievementService2 = createAchievementService(config);

  firelight::ServiceAccessor::setAchievementService(achievementService2.get());

  // Set up the models for QML
  // ***********************************************
  firelight::library::EntryListModel entryListModel(userLibrary);
  firelight::library::EntrySortFilterListModel entrySearchModel;
  entrySearchModel.setSourceModel(&entryListModel);

  QObject::connect(&libScanner2,
                   &firelight::library::LibraryScanner2::scanFinished,
                   &entryListModel, &firelight::library::EntryListModel::reset,
                   Qt::QueuedConnection);

  firelight::gui::PlatformListModel platformListModel;
  firelight::shop::ShopItemModel shopItemModel;

  firelight::gui::ContentDirectoryModel contentDirectoryModel(userLibrary);

  firelight::ServiceAccessor::setLibraryService(&userLibrary);

  firelight::mods::SqliteModRepository modRepository;
  firelight::ManagerAccessor::setModRepository(&modRepository);

  firelight::settings::SqliteSettingsRepository settingsRepository(
      (defaultAppDataPathString + "/settings.db").toStdString());
  //   QObject::connect(
  //     &libraryDatabase,
  //     &firelight::db::SqliteLibraryDatabase::contentDirectoriesUpdated,
  //     &libraryManager, &LibraryScanner::startScan);
  //
  //   QObject::connect(&libraryManager, &LibraryScanner::scanFinished,
  //   &libModel,
  //                    &firelight::gui::LibraryItemModel::refresh);
  //
  //   libraryManager.startScan();

  //   qRegisterMetaType<firelight::gui::GamepadMapping>("GamepadMapping");

  firelight::settings::SettingsService settingsService(settingsRepository);
  firelight::settings::SettingsService::setInstance(&settingsService);

  const auto catalogPath = (QCoreApplication::applicationDirPath() + "/system/settings").toStdString();
  if (!firelight::settings::SettingsCatalog::instance().loadFromDirectory(catalogPath)) {
    spdlog::critical("Could not load the settings catalog from {}", catalogPath);
    return 1;
  }

  firelight::input::InputSettingsApplier inputSettingsApplier(inputService, settingsService);
  firelight::input::ControllerSettingsApplier controllerSettingsApplier(inputService, settingsService);

  qmlRegisterType<EmulatorItem>("Firelight", 1, 0, "EmulatorItem");
  qmlRegisterType<firelight::input::GamepadStatusItem>("Firelight", 1, 0,
                                                       "GamepadStatus");
  qmlRegisterType<firelight::gui::GamepadProfileItem>("Firelight", 1, 0,
                                                      "GamepadProfile");
  qmlRegisterType<firelight::mods::ModInfoItem>("Firelight", 1, 0, "ModInfo");
  qmlRegisterType<firelight::achievements::RetroAchievementsGameItem>("Firelight", 1, 0, "RetroAchievementsGame");
  qmlRegisterType<firelight::LibraryEntryItem>("Firelight", 1, 0,
                                               "LibraryEntry");
  qmlRegisterType<firelight::saves::SuspendPointsItem>("Firelight", 1, 0,
                                                       "SuspendPoints");

  qmlRegisterType<firelight::saves::SaveFilesItem>("Firelight", 1, 0,
                                                   "SaveDataInformation");

  qmlRegisterType<firelight::input::InputMappingsModel>("Firelight", 1, 0,
                                                        "InputMappingsModel");
  qmlRegisterType<firelight::gui::ShortcutsModel>("Firelight", 1, 0, "ShortcutsModel");
  qmlRegisterType<firelight::gui::ControllerListModel>("Firelight", 1, 0,
                                                       "GamepadListModel");
  qmlRegisterType<firelight::settings::EmulationSettingsModel>(
      "Firelight", 1, 0, "EmulationSettingsModel");
  qmlRegisterType<firelight::activity::GameActivityListModel>(
      "Firelight", 1, 0, "GameActivityModel");
  qmlRegisterType<firelight::settings::SettingBinding>("Firelight", 1, 0, "SettingBinding");
  qmlRegisterType<firelight::gui::FocusAction>("Firelight", 1, 0, "FLAction");
  qmlRegisterType<firelight::gui::FocusInfo>("Firelight", 1, 0, "FLFocus");
  qmlRegisterSingletonInstance("Firelight", 1, 0, "FocusNavigator", new firelight::gui::FocusNavigator(&app));

  QNetworkInformation::loadDefaultBackend();
  if (QNetworkInformation::instance()->reachability() ==
      QNetworkInformation::Reachability::Online) {
    achievementService2->syncNow();
  }

  QObject::connect(
      QNetworkInformation::instance(),
      &QNetworkInformation::reachabilityChanged,
      [&achievementService2](QNetworkInformation::Reachability reachability) {
        if (reachability == QNetworkInformation::Reachability::Online) {
          achievementService2->syncNow();
        }
      });

  // QQmlNetworkAccessManagerFactory::createOrUpdate();
  // QNetworkAccessManager *manager = new QNetworkAccessManager();
  // QNetworkDiskCache *diskCache = new QNetworkDiskCache();
  // QString directory =
  // QStandardPaths::writableLocation(QStandardPaths::CacheLocation)
  //         + QLatin1StringView("/cacheDir/");
  // diskCache->setCacheDirectory(directory);
  // manager->setCache(diskCache);

  firelight::emulation::EmulationService emuService(userLibrary,
                                                    settingsService);
  firelight::emulation::EmulationService::setInstance(&emuService);

  firelight::emulation::ShortcutActions shortcutActions(
      [] {
        const auto emulator = firelight::emulation::EmulationService::getInstance()->getCurrentEmulatorInstance();
        return emulator && emulator->hardcoreModeActive();
      },
      firelight::emulation::ShortcutActions::Intents{});
  firelight::ServiceAccessor::setShortcutActions(&shortcutActions);

  firelight::settings::SettingWatcher onlyPlayerOneHotkeysWatcher(
      settingsService, "only-player-one-hotkeys",
      [&inputService](const std::string &value) { inputService.setOnlyPlayerOneHotkeys(value == "true"); });

  firelight::emulation::ShortcutDispatcher shortcutDispatcher(shortcutActions);
  shortcutActions.setIntents({
      .openQuickMenu = [&] { emit shortcutDispatcher.openQuickMenuRequested(); },
      .openRewindMenu = [&] { emit shortcutDispatcher.openRewindMenuRequested(); },
      .toggleFullscreen = [&] { emit shortcutDispatcher.toggleFullscreenRequested(); },
      .resetGame = [&] { emuService.resetGame(); },
      .notify = [&](const std::string &message) { emit shortcutDispatcher.notified(QString::fromStdString(message)); },
  });

  firelight::gui::LibraryFolderListModel libraryFolderListModel;

  QObject::connect(&libraryFolderListModel,
                   &firelight::gui::LibraryFolderListModel::folderDeleted,
                   &entryListModel, &firelight::library::EntryListModel::reset,
                   Qt::QueuedConnection);

  auto cache = new CachingNetworkAccessManagerFactory();

  firelight::audio::UiSoundPlayer uiSoundPlayer(settingsService);
  app.setSoundPlayer(&uiSoundPlayer);

  firelight::discord::DiscordManager discordManager;
  discordManager.initialize();
  firelight::ManagerAccessor::setDiscordManager(&discordManager);

  std::unique_ptr<firelight::cli::LaunchVerifier> launchVerifier;
  if (cliOptions.action == firelight::cli::CliAction::VerifyLaunch) {
    launchVerifier = std::make_unique<firelight::cli::LaunchVerifier>(emuService, shortcutActions,
                                                                      cliOptions.verifyFrames, cliOptions.exitOnClose);
  }

  QQmlApplicationEngine engine;
  engine.setNetworkAccessManagerFactory(cache);
  // engine.networkAccessManager()->setCache(diskCache);

  // engine.addUrlInterceptor(&imageCacheUrlInterceptor);
  engine.addImageProvider("gameImages", gameImageProvider);

  engine.rootContext()->setContextProperty(
      "FilesystemUtils", new firelight::gui::FilesystemUtils());
  engine.rootContext()->setContextProperty("UiSoundPlayer", &uiSoundPlayer);
  engine.rootContext()->setContextProperty("ImageUtils", new firelight::gui::ImageUtils());
  engine.rootContext()->setContextProperty("EventEmitter",
                                           new firelight::gui::EventEmitter());
  engine.rootContext()->setContextProperty("OldRouter", new firelight::gui::Router());
  engine.rootContext()->setContextProperty("platform_model",
                                           &platformListModel);
  engine.rootContext()->setContextProperty("shop_item_model", &shopItemModel);
  engine.rootContext()->setContextProperty("SaveManager", &saveManagerProxy);
  engine.rootContext()->setContextProperty("ContentDirectoryModel",
                                           &contentDirectoryModel);
  engine.rootContext()->setContextProperty("LibraryEntryModel",
                                           &entryListModel);
  engine.rootContext()->setContextProperty("FilteredLibraryEntryModel",
                                           &entrySearchModel);

  auto *inputServiceProxy =
      new firelight::gui::QtInputServiceProxy(inputService, settingsService);
  engine.rootContext()->setContextProperty("InputService", inputServiceProxy);
  engine.rootContext()->setContextProperty("ShortcutDispatcher", &shortcutDispatcher);
  engine.rootContext()->setContextProperty(
      "EmulationService", new firelight::gui::QtEmulationServiceProxy());
  engine.rootContext()->setContextProperty(
      "AchievementService", new firelight::gui::QtAchievementServiceProxy());

  engine.rootContext()->setContextProperty("LibraryFolderModel",
                                           &libraryFolderListModel);

  auto resizeHandler = new firelight::gui::WindowResizeHandler();
  engine.rootContext()->setContextProperty("window_resize_handler",
                                           resizeHandler);
  auto inputMethodDetectionHandler =
      new firelight::gui::InputMethodDetectionHandler();
  engine.rootContext()->setContextProperty("InputMethodManager",
                                           inputMethodDetectionHandler);

  auto *frameFilter = new WindowsFrameFilter();
  app.installNativeEventFilter(frameFilter);
  engine.rootContext()->setContextProperty("WindowFrame", frameFilter);

  firelight::cli::StartupOptions::Data startupData;
  startupData.fullscreenOverride = cliOptions.fullscreen ? 1 : (cliOptions.windowed ? 0 : -1);
  startupData.startupRoute = QString::fromStdString(cliOptions.startupRoute);
  startupData.exitOnClose = cliOptions.exitOnClose;
  startupData.launchOptions = cliOptions.launchOptions;
  if (!cliOptions.romPath.empty()) {
    startupData.romPath = QFileInfo(QString::fromStdString(cliOptions.romPath)).absoluteFilePath();
  }

  engine.rootContext()->setContextProperty("StartupOptions",
                                           new firelight::cli::StartupOptions(std::move(startupData)));

  QObject::connect(
      &engine, &QQmlApplicationEngine::objectCreationFailed, &app,
      []() { QCoreApplication::exit(EXIT_ROOT_OBJECT_FAILED); }, Qt::QueuedConnection);
  engine.loadFromModule("QMLFirelight", "Main4");

  // objectCreationFailed only queues an exit, so without this the startup below
  // runs on a null root object and crashes before the exit is delivered
  if (engine.rootObjects().isEmpty()) {
    spdlog::error("The QML root object failed to load");
    return EXIT_ROOT_OBJECT_FAILED;
  }

  QObject *rootObject = engine.rootObjects().value(0);
  auto window = qobject_cast<QQuickWindow *>(rootObject);
  window->installEventFilter(resizeHandler);
  window->installEventFilter(inputMethodDetectionHandler);

  window->installEventFilter(inputServiceProxy);

  auto keyboardHandler = new firelight::input::KeyboardInputHandler();
  window->installEventFilter(keyboardHandler);

  inputService.setKeyboard(
      std::shared_ptr<firelight::input::IGamepad>(keyboardHandler));

  auto inputLoopFuture = QtConcurrent::run([&] { sdlDevices.run(); });

  QObject::connect(window, &QQuickWindow::afterRendering,
                   [&]() { discordManager.runCallbacks(); });

  window->setIcon(QIcon("qrc:images/firelight-logo"));

  engine.rootContext()->setContextProperty("sfx_player",
                                           new firelight::audio::SfxPlayer());

  int exitCode = QApplication::exec();

  spdlog::info("Exiting QApplication");

  sdlDevices.stop();
  inputLoopFuture.waitForFinished();

  QThreadPool::globalInstance()->waitForDone();

  // Hiding waits for the render thread to finish its frame, so the game isn't destroyed under it
  window->hide();
  if (emuService.isGameRunning()) {
    emuService.stopEmulation();
  }

  if (launchVerifier && !launchVerifier->passed()) {
    exitCode = EXIT_LAUNCH_FAILED;
  }

  // engine.removeImageProvider("gameImages");
  // TODO: Let daemons finish

  return exitCode;
}

#include "emulation_service.hpp"

#include <firelight/cores/platform_cores.hpp>
#include <firelight/settings/settings_catalog.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/saves/isave_manager.hpp>

#include <QCoreApplication>
#include <QFile>
#include <QFileInfo>
#include <audio/audio_manager.hpp>
#include <library/rom_file.hpp>
#include <library/rom_importer.hpp>
#include <firelight/libretro/core.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <libretro/core_configuration.hpp>
#include <spdlog/spdlog.h>

firelight::emulation::EmulationService
    *firelight::emulation::EmulationService::s_emuServiceInstance = nullptr;

namespace firelight::emulation {

namespace {

// Where the bundled libretro cores live, relative to the executable
#if defined(_WIN32)
constexpr auto CORE_DIRECTORY = "/system/_cores/windows/";
constexpr auto CORE_EXTENSION = ".dll";
#elif defined(__APPLE__)
constexpr auto CORE_DIRECTORY = "/";
constexpr auto CORE_EXTENSION = ".dylib";
#elif defined(__linux__)
constexpr auto CORE_DIRECTORY = "/system/_cores/linux/";
constexpr auto CORE_EXTENSION = ".so";
#else
constexpr auto CORE_DIRECTORY = "/";
constexpr auto CORE_EXTENSION = "";
#endif

std::string coreLibraryPath(const int platformId) {
  return QCoreApplication::applicationDirPath().toStdString() + CORE_DIRECTORY + coreNameForPlatform(platformId) +
         CORE_EXTENSION;
}

std::future<EmulatorInstance *> failed(std::string reason) {
  std::promise<EmulatorInstance *> promise;
  promise.set_value(nullptr);
  EventDispatcher::instance().publish(GameLoadFailedEvent{.reason = std::move(reason)});
  return promise.get_future();
}

} // namespace

EmulationService::EmulationService(library::IUserLibrary &library,
                                   settings::SettingsService &settingsService)
    : m_settingsService(settingsService), m_library(library) {}
EmulationService::~EmulationService() {
  spdlog::info("[EmulationService] Stopping EmulationService");
}

std::future<EmulatorInstance *> EmulationService::loadFile(const std::string &path, const LaunchOptions &options) {
  const QFileInfo file(QString::fromStdString(path));
  const auto name = "\"" + file.fileName().toStdString() + "\"";

  if (!file.isFile()) {
    spdlog::warn("[EmulationService] No file at {}", path);
    return failed("Could not find " + name + ".");
  }

  const library::RomImporter importer(m_library);
  std::vector<library::RomFileInfo> roms;

  if (library::RomImporter::isArchive(file)) {
    auto archive = importer.importArchive(file, library::KnownFiles::Rehash);
    if (archive.gamesFound > 1) {
      return failed(name + " has more than one game in it.");
    }

    roms = std::move(archive.imported);
  } else if (library::RomImporter::isRom(file)) {
    if (const auto rom = importer.importRom(file, library::KnownFiles::Rehash)) {
      roms.push_back(*rom);
    }
  } else {
    return failed(name + " is not a type of file Firelight can play.");
  }

  if (roms.empty()) {
    return failed("Could not add " + name + " to the library.");
  }

  const auto entry = m_library.getEntryWithContentHash(QString::fromStdString(roms.front().m_contentHash));
  if (!entry) {
    spdlog::error("[EmulationService] No entry for {} after adding it to the library", path);
    return failed("Could not add " + name + " to the library.");
  }

  return loadEntry(entry->id, options);
}

library::RunConfiguration
EmulationService::firstLaunchable(const std::vector<library::RunConfiguration> &runConfigurations) const {
  for (const auto &runConfig : runConfigurations) {
    if (runConfig.type != library::RunConfiguration::TYPE_ROM) {
      continue;
    }

    const auto rom = m_library.getRomFile(runConfig.romId);
    if (rom && QFile::exists(QString::fromStdString(rom->m_inArchive ? rom->m_archivePathName : rom->m_filePath))) {
      return runConfig;
    }
  }

  return runConfigurations.front();
}

std::future<EmulatorInstance *> EmulationService::loadEntry(int entryId, const LaunchOptions &options) {
  if (m_emulatorInstance) {
    stopEmulation();
  }

  spdlog::info("[EmulationService] Loading entry with id {}", entryId);

  auto entry = m_library.getEntry(entryId);

  if (!entry.has_value()) {
    spdlog::warn("[EmulationService] Entry with id {} does not exist", entryId);
    return failed("That game is not in the library any more.");
  }

  auto runConfigurations = m_library.getRunConfigurations(entry->contentHash);

  if (runConfigurations.empty()) {
    spdlog::warn("[EmulationService] No run configuration found for "
                 "entry with id {}",
                 entryId);
    return failed("Nothing left to launch this game with.");
  }

  const auto runConfig = firstLaunchable(runConfigurations);
  spdlog::info("[EmulationService] Got run configuration for entry with "
               "contentHash {}: {}",
               entry->contentHash.toStdString(), runConfig.id);

  if (runConfig.type == library::RunConfiguration::TYPE_ROM) {
    auto romId = runConfig.romId;
    auto romInfo = m_library.getRomFile(romId);

    if (!romInfo.has_value()) {
      spdlog::warn("[EmulationService] Rom file with id {} does not exist", romId);
      return failed("Nothing left to launch this game with.");
    }

    auto filePath = QString::fromStdString(romInfo->m_filePath);
    if (romInfo->m_inArchive) {
      filePath = QString::fromStdString(romInfo->m_archivePathName);
    }

    auto file = QFile(filePath);
    if (!file.exists()) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    filePath.toStdString());
      return failed("The file for this game is not where the library expects it.");
    }

    if (!file.open(QIODevice::ReadOnly)) {
      spdlog::error("[EmulationService] Couldn't open {}: {}", filePath.toStdString(),
                    file.errorString().toStdString());
      return failed("Could not read this game's files.");
    }

    auto bytes = file.readAll();
    file.close();

    auto rom = library::RomFile(
        QString::fromStdString(romInfo->m_filePath), bytes.data(), bytes.size(),
        QString::fromStdString(romInfo->m_archivePathName));

    if (rom.inArchive() &&
        !std::filesystem::exists(rom.getArchivePathName().toStdString())) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    rom.getArchivePathName().toStdString());
      return failed("The file for this game is not where the library expects it.");
    }

    if (!rom.inArchive() &&
        !std::filesystem::exists(rom.getFilePath().toStdString())) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    rom.getFilePath().toStdString());
      return failed("The file for this game is not where the library expects it.");
    }

    rom.load();

    if (!rom.isValid()) {
      spdlog::error("[EmulationService] Failed to load content for entry {}", entryId);
      return failed("Could not read this game's files.");
    }

    std::string corePath = coreLibraryPath(entry->platformId);
    const auto saveSlotNumber = options.saveSlot.value_or(static_cast<int>(entry->activeSaveSlot));

    QByteArray saveDataBytes;
    const auto saveData = getSaveManager()->readSaveData(rom.getContentHash().toStdString(), saveSlotNumber);
    if (saveData.has_value()) {
      saveDataBytes = QByteArray(saveData->getSaveRamData().data(),
                                 saveData->getSaveRamData().size());
    }

    m_currentEntry = entry.value();
    m_currentContentHash = m_currentEntry.contentHash.toStdString();

    auto platform = platforms::getPlatform(
        m_currentEntry.platformId);
    if (platform) {
      m_currentPlatform = *platform;
    }

    const auto &catalog = settings::SettingsCatalog::instance();
    const auto coreName = coreNameForPlatform(m_currentPlatform.id);
    auto coreConfig = std::make_shared<CoreConfiguration>(
        m_currentEntry.contentHash.toStdString(), m_currentPlatform.id, catalog.settingsForCore(coreName),
        catalog.coreDefaults(coreName), m_settingsService);

    std::unique_ptr<::libretro::Core> m_core;
    try {
      m_core = std::make_unique<::libretro::Core>(libretro::CoreRunConfig{
          .corePath = corePath,
          .configProvider = coreConfig,
          .systemDirectory = getCoreSystemDirectory(),
          .saveDirectory = getCoreSystemDirectory(),
      });
    } catch (const std::exception &e) {
      spdlog::error("[EmulationService] Failed to load core for entry {}: {}", entryId, e.what());
      return failed("The emulator core for this system could not be started.");
    }

    std::unique_ptr<libretro::CoreInputAdapter> input;
    if (auto profile = libretro::inputProfileForCore(coreName); profile && getLayoutRegistry() &&
                                                                getControllerInput() && getPortSetupSource()) {
      input = std::make_unique<libretro::CoreInputAdapter>(std::move(*profile), *getLayoutRegistry(),
                                                           *getControllerInput(), *getPortSetupSource());
    }
    if (!input) {
      spdlog::warn("[EmulationService] No input profile for {}: the game won't get any input", coreName);
    }

    auto contentBytes = rom.getContentBytes();

    auto instance = std::make_unique<EmulatorInstance>(
        std::move(m_core), rom.getFilePath().toStdString(), m_currentContentHash, entry->platformId,
        saveSlotNumber, std::vector<uint8_t>(contentBytes.begin(), contentBytes.end()),
        std::vector<uint8_t>(saveDataBytes.begin(), saveDataBytes.end()), std::move(input));

    {
      std::lock_guard lock(m_instanceMutex);
      m_emulatorInstance = std::move(instance);
    }

    EventDispatcher::instance().publish(GameLoadedEvent{});

    std::promise<EmulatorInstance *> promise;
    promise.set_value(m_emulatorInstance.get());
    return promise.get_future();
  }

  // if (runConfig.type == library::RunConfiguration::TYPE_PATCH) {
  //   auto romId = runConfig.romId;
  //   auto romInfo = m_library.getRomFile(romId);
  //
  //   if (!romInfo.has_value()) {
  //     return {};
  //   }
  //
  //   auto rom = library::RomFile(QString::fromStdString(romInfo->m_filePath));
  //
  //   rom.load();
  //
  //   if (!rom.isValid()) {
  //     return {};
  //   }
  //
  //   auto patchId = runConfig.patchId;
  //   auto patch = m_library.getPatchFile(patchId);
  //
  //   if (!patch.has_value()) {
  //     return {};
  //   }
  //
  //   patch->load();
  //   rom.applyPatchToContentBytes(*patch);
  //
  //   std::string corePath = coreLibraryPath(entry->platformId);
  //
  //   QByteArray saveDataBytes;
  //   const auto saveData =
  //   getSaveManager()->readSaveData(rom.getContentHash(),
  //                                                        entry->activeSaveSlot);
  //   if (saveData.has_value()) {
  //     saveDataBytes = QByteArray(saveData->getSaveRamData().data(),
  //                                saveData->getSaveRamData().size());
  //   }
  //
  //   return {};
  // }

  spdlog::warn("[EmulationService] Can't launch run configuration {} of type {}", runConfig.id, runConfig.type);
  return failed("Patched games can't be launched yet.");
}
void EmulationService::stopEmulation() {
  setSuspended(false);
  bool gameStarted;
  {
    std::lock_guard lock(m_instanceMutex);
    gameStarted = m_emulatorInstance && m_emulatorInstance->isInitialized();
    m_emulatorInstance.reset();
  }
  EventDispatcher::instance().publish(EmulationStoppedEvent{.gameStarted = gameStarted});
}

void EmulationService::suspend() {
  if (!isGameRunning()) {
    return;
  }

  setSuspended(true);
}

void EmulationService::resume() {
  if (!isGameRunning()) {
    return;
  }

  setSuspended(false);
}

bool EmulationService::isSuspended() const { return m_suspended; }

void EmulationService::setSuspended(const bool suspended) {
  if (m_suspended == suspended) {
    return;
  }

  m_suspended = suspended;
  EventDispatcher::instance().publish(GameSuspendedChangedEvent{.suspended = suspended});
}

void EmulationService::resetGame() { submitToCurrentEmulator({.type = EmulatorCommandType::ResetGame}); }

bool EmulationService::submitToCurrentEmulator(const EmulatorCommand &command) {
  std::lock_guard lock(m_instanceMutex);

  if (!m_emulatorInstance) {
    return false;
  }

  m_emulatorInstance->submitCommand(command);

  return true;
}

EmulatorInstance *EmulationService::getCurrentEmulatorInstance() {
  return m_emulatorInstance.get();
}

bool EmulationService::isGameRunning() const {
  return m_emulatorInstance != nullptr;
}

std::optional<std::string> EmulationService::getCurrentGameName() const {
  return isGameRunning() ? m_currentEntry.displayName.toStdString() : "";
}
std::optional<library::Entry> EmulationService::getCurrentEntry() {
  return isGameRunning() ? std::optional(m_currentEntry) : std::nullopt;
}

std::optional<platforms::Platform>
EmulationService::getCurrentPlatform() const {
  return m_currentPlatform;
}
} // namespace firelight::emulation

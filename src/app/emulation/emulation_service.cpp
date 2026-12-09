#include "emulation_service.hpp"

#include "input2/input_service.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>
#include <firelight/saves/isave_manager.hpp>

#include <QFile>
#include <audio/audio_manager.hpp>
#include <library/rom_file.hpp>
#include <libretro/core.hpp>
#include <spdlog/spdlog.h>

firelight::emulation::EmulationService
    *firelight::emulation::EmulationService::s_emuServiceInstance = nullptr;

namespace firelight::emulation {

namespace {

// Where the bundled libretro cores live, relative to the working directory
#if defined(_WIN32)
constexpr auto CORE_DIRECTORY = "./system/_cores/windows/";
constexpr auto CORE_EXTENSION = ".dll";
#elif defined(__APPLE__)
constexpr auto CORE_DIRECTORY = "";
constexpr auto CORE_EXTENSION = ".dylib";
#elif defined(__linux__)
constexpr auto CORE_DIRECTORY = "./system/_cores/linux/";
constexpr auto CORE_EXTENSION = ".so";
#else
constexpr auto CORE_DIRECTORY = "";
constexpr auto CORE_EXTENSION = "";
#endif

// The libretro core Firelight runs for each platform; empty if it has none
std::string coreName(const int platformId) {
  switch (platformId) {
  case platforms::PLATFORM_ID_GAMEBOY:
  case platforms::PLATFORM_ID_GAMEBOY_COLOR:
    return "gambatte_libretro";
  case platforms::PLATFORM_ID_GAMEBOY_ADVANCE:
    return "mgba_libretro";
  case platforms::PLATFORM_ID_NES:
    return "fceumm_libretro";
  case platforms::PLATFORM_ID_SNES:
    return "snes9x_libretro";
  case platforms::PLATFORM_ID_N64:
    return "mupen64plus_next_libretro";
  case platforms::PLATFORM_ID_NINTENDO_DS:
    return "melondsds_libretro";
  case platforms::PLATFORM_ID_SG1000:
  case platforms::PLATFORM_ID_SEGA_GENESIS:
  case platforms::PLATFORM_ID_SEGA_GAMEGEAR:
  case platforms::PLATFORM_ID_SEGA_MASTER_SYSTEM:
    return "genesis_plus_gx_libretro";
  case platforms::PLATFORM_ID_PLAYSTATION_PORTABLE:
    return "ppsspp_libretro";
  case platforms::PLATFORM_ID_TURBOGRAFX16:
    return "mednafen_supergrafx_libretro";
  case platforms::PLATFORM_ID_POKEMON_MINI:
    return "pokemini_libretro";
  case platforms::PLATFORM_ID_WONDERSWAN:
    return "mednafen_wswan_libretro";
  case platforms::PLATFORM_ID_NEOGEO_POCKET:
    return "mednafen_ngp_libretro";
  default:
    return "";
  }
}

// The path of the libretro core library for this platform
std::string coreLibraryPath(const int platformId) {
  return std::string(CORE_DIRECTORY) + coreName(platformId) + CORE_EXTENSION;
}

} // namespace

EmulationService::EmulationService(library::IUserLibrary &library,
                                   settings::SettingsService &settingsService)
    : m_settingsService(settingsService), m_library(library) {}
EmulationService::~EmulationService() {
  spdlog::info("[EmulationService] Stopping EmulationService");
}
std::future<EmulatorInstance *> EmulationService::loadEntry(int entryId) {
  if (m_emulatorInstance) {
    stopEmulation();
  }

  spdlog::info("[EmulationService] Loading entry with id {}", entryId);

  auto entry = m_library.getEntry(entryId);

  if (!entry.has_value()) {
    spdlog::warn("[EmulationService] Entry with id {} does not exist", entryId);
    EventDispatcher::instance().publish(GameLoadFailedEvent{});

    std::promise<EmulatorInstance *> promise;
    promise.set_value(nullptr);
    return promise.get_future();
  }

  auto runConfigurations = m_library.getRunConfigurations(entry->contentHash);

  if (runConfigurations.empty()) {
    spdlog::warn("[EmulationService] No run configuration found for "
                 "entry with id {}",
                 entryId);
    return {};
  }

  auto runConfig = runConfigurations[0];
  spdlog::info("[EmulationService] Got run configuration for entry with "
               "contentHash {}: {}",
               entry->contentHash.toStdString(), runConfig.id);

  if (runConfig.type == library::RunConfiguration::TYPE_ROM) {
    auto romId = runConfig.romId;
    auto romInfo = m_library.getRomFile(romId);

    if (!romInfo.has_value()) {
      return {};
    }

    auto filePath = QString::fromStdString(romInfo->m_filePath);
    if (romInfo->m_inArchive) {
      filePath = QString::fromStdString(romInfo->m_archivePathName);
    }

    auto file = QFile(filePath);
    if (!file.exists()) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    filePath.toStdString());
      return {};
    }

    file.open(QIODevice::ReadOnly);
    auto bytes = file.readAll();
    file.close();

    auto rom = library::RomFile(
        QString::fromStdString(romInfo->m_filePath), bytes.data(), bytes.size(),
        QString::fromStdString(romInfo->m_archivePathName));

    if (rom.inArchive() &&
        !std::filesystem::exists(rom.getArchivePathName().toStdString())) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    rom.getArchivePathName().toStdString());
      return {};
    }

    if (!rom.inArchive() &&
        !std::filesystem::exists(rom.getFilePath().toStdString())) {
      spdlog::error("[EmulationService] Content path doesn't exist: {}",
                    rom.getFilePath().toStdString());
      return {};
    }

    rom.load();

    std::string corePath = coreLibraryPath(entry->platformId);

    QByteArray saveDataBytes;
    const auto saveData = getSaveManager()->readSaveData(rom.getContentHash().toStdString(),
                                                         entry->activeSaveSlot);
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

    auto coreConfig = std::make_shared<CoreConfiguration>(
        m_currentEntry.contentHash.toStdString(), m_currentPlatform,
        m_settingsService);

    auto m_core = std::make_unique<::libretro::Core>(m_currentEntry.platformId,
                                                     corePath, coreConfig,
                                                     getCoreSystemDirectory());

    auto contentBytes = rom.getContentBytes();

    m_emulatorInstance = std::make_unique<EmulatorInstance>(
        std::move(m_core), rom.getFilePath().toStdString(),
        m_currentContentHash, entry->platformId, entry->activeSaveSlot,
        std::vector<uint8_t>(contentBytes.begin(), contentBytes.end()),
        std::vector<uint8_t>(saveDataBytes.begin(), saveDataBytes.end()));

    EventDispatcher::instance().publish(GameLoadedEvent{});
    // return m_emulatorInstance.get();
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

  return std::async(std::launch::async, [this]() -> EmulatorInstance * {
    return m_emulatorInstance.get();
  });
}
void EmulationService::stopEmulation() {
  m_emulatorInstance.reset();
  EventDispatcher::instance().publish(EmulationStoppedEvent{});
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

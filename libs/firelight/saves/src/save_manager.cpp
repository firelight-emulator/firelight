#include "firelight/saves/detail/md5.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/saves/metadata_files.hpp>
#include <firelight/saves/save_events.hpp>
#include <firelight/saves/save_manager_impl.hpp>
#include <firelight/util/files.hpp>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <future>
#include <optional>
#include <random>
#include <spdlog/spdlog.h>
#include <string_view>
#include <system_error>
#include <vector>

namespace fs = std::filesystem;

namespace firelight::saves {
namespace {
int64_t nowMs() {
  using namespace std::chrono;
  return duration_cast<milliseconds>(system_clock::now().time_since_epoch()).count();
}

// Last-modified time of a file as int64 milliseconds since the Unix epoch
int64_t fileMtimeMs(const fs::path &p) {
  std::error_code ec;
  const auto ftime = fs::last_write_time(p, ec);
  if (ec) {
    return 0;
  }
  using namespace std::chrono;
  const auto sctp =
      time_point_cast<system_clock::duration>(ftime - fs::file_time_type::clock::now() + system_clock::now());
  return duration_cast<milliseconds>(sctp.time_since_epoch()).count();
}

// Convert a possibly-file:// URL into a filesystem path
std::string stripFileUrl(std::string s) {
  constexpr std::string_view SCHEME = "file://";
  if (s.rfind(SCHEME, 0) == 0) {
    s.erase(0, SCHEME.size());
  }
  if (s.size() >= 3 && s[0] == '/' && ((s[1] >= 'A' && s[1] <= 'Z') || (s[1] >= 'a' && s[1] <= 'z')) && s[2] == ':') {
    s.erase(0, 1);
  }
  return s;
}

// A random version 4 uuid, as lowercase 8-4-4-4-12 hex
std::string newUuid() {
  thread_local std::mt19937_64 generator = [] {
    std::random_device device;
    std::seed_seq seed{device(), device(), device(), device()};
    return std::mt19937_64(seed);
  }();

  std::array<uint8_t, 16> bytes{};
  for (size_t i = 0; i < bytes.size(); i += 8) {
    const auto value = generator();
    for (size_t j = 0; j < 8; ++j) {
      bytes[i + j] = static_cast<uint8_t>(value >> (j * 8));
    }
  }

  bytes[6] = (bytes[6] & 0x0F) | 0x40;
  bytes[8] = (bytes[8] & 0x3F) | 0x80;

  constexpr auto HEX = "0123456789abcdef";
  std::string uuid;
  for (size_t i = 0; i < bytes.size(); ++i) {
    if (i == 4 || i == 6 || i == 8 || i == 10) {
      uuid += '-';
    }

    uuid += HEX[bytes[i] >> 4];
    uuid += HEX[bytes[i] & 0x0F];
  }

  return uuid;
}

// The uuid already recorded, or a new one when there isn't one
std::string keepOrMakeUuid(const std::string &recorded) { return recorded.empty() ? newUuid() : recorded; }

// The time already recorded, or fallback when there isn't one
int64_t keepTimeOr(const int64_t recorded, const int64_t fallback) { return recorded > 0 ? recorded : fallback; }

// Whether a file exists and holds exactly these bytes
bool hasSameBytes(const fs::path &file, const std::vector<char> &bytes) {
  std::error_code ec;
  const auto size = file_size(file, ec);
  if (ec || size != bytes.size()) {
    return false;
  }

  std::ifstream in(file, std::ios::binary);
  std::vector<char> existing(size);
  in.read(existing.data(), static_cast<std::streamsize>(size));
  return in.good() && existing == bytes;
}

// Moves each entry of source into destination unless destination has one by that name, then removes source if it's
// empty. Returns whether anything moved
bool mergeFolder(const fs::path &source, const fs::path &destination) {
  std::error_code ec;
  create_directories(destination, ec);

  std::vector<fs::path> entries;
  for (const auto &entry : fs::directory_iterator(source, ec)) {
    entries.push_back(entry.path());
  }

  auto movedAnything = false;
  for (const auto &entry : entries) {
    const auto target = destination / entry.filename();

    if (exists(target, ec)) {
      spdlog::warn("Not moving {} onto an existing save at {}", entry.string(), target.string());
      continue;
    }

    fs::rename(entry, target, ec);

    if (ec) {
      spdlog::error("Failed to move {}: {}", entry.string(), ec.message());
      ec.clear();
      continue;
    }

    movedAnything = true;
  }

  if (is_empty(source, ec)) {
    fs::remove(source, ec);
  }

  return movedAnything;
}

// The number in a folder named "slot" followed by digits, or nothing for any other name
std::optional<int> slotNumberOf(const fs::path &folder) {
  constexpr std::string_view PREFIX = "slot";
  const auto name = folder.filename().string();
  if (name.size() <= PREFIX.size() || !name.starts_with(PREFIX)) {
    return std::nullopt;
  }

  const auto digits = std::string_view(name).substr(PREFIX.size());
  if (digits.size() > 4 || !std::ranges::all_of(digits, [](const char c) { return c >= '0' && c <= '9'; })) {
    return std::nullopt;
  }

  return std::stoi(std::string(digits));
}

// Whether a folder is a game's saves in the old layout: named with a content hash and holding a slot folder
// This is just used to migrate to the new profile layout
bool isOldSave(const fs::path &folder) {
  const auto name = folder.filename().string();
  if (name.size() != 32 ||
      !std::ranges::all_of(name, [](const char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f'); })) {
    return false;
  }

  std::error_code ec;
  for (const auto &entry : fs::directory_iterator(folder, ec)) {
    if (entry.is_directory(ec) && slotNumberOf(entry.path())) {
      return true;
    }
  }

  return false;
}

// Gives each of a game's save files and suspend points that has no metadata file a new one, timed by the file
void addMissingMetadata(const SavePaths &paths, const std::string &contentHash) {
  std::error_code ec;
  for (const auto &slotEntry : fs::directory_iterator(paths.getGameDirectory(contentHash), ec)) {
    const auto saveSlot = slotNumberOf(slotEntry.path());
    if (!saveSlot) {
      continue;
    }

    const auto saveFile = paths.getSaveFile(contentHash, *saveSlot);
    const auto saveMetadataFile = paths.getSaveMetadataFile(contentHash, *saveSlot);
    if (exists(saveFile, ec) && !exists(saveMetadataFile, ec)) {
      const auto modifiedAt = fileMtimeMs(saveFile);
      writeSaveMetadata(saveMetadataFile,
                        SaveMetadata{.uuid = newUuid(), .createdAt = modifiedAt, .modifiedAt = modifiedAt});
    }

    const auto pointsFolder = paths.getSuspendPointDirectory(contentHash, *saveSlot, 1).parent_path();
    for (const auto &pointEntry : fs::directory_iterator(pointsFolder, ec)) {
      const auto suspendPointSlot = slotNumberOf(pointEntry.path());
      if (!suspendPointSlot || *suspendPointSlot < 1) {
        continue;
      }

      const auto stateFile = paths.getSuspendPointStateFile(contentHash, *saveSlot, *suspendPointSlot);
      const auto pointMetadataFile = paths.getSuspendPointMetadataFile(contentHash, *saveSlot, *suspendPointSlot);
      if (exists(stateFile, ec) && !exists(pointMetadataFile, ec)) {
        const auto modifiedAt = fileMtimeMs(stateFile);
        writePointMetadata(pointMetadataFile,
                           PointMetadata{.uuid = newUuid(), .createdAt = modifiedAt, .modifiedAt = modifiedAt});
      }
    }
  }
}

// Whether suspendPointSlot is a suspend point slot, logs an error when it isn't
bool isSuspendPointSlot(const std::string &contentHash, const int saveSlot, const int suspendPointSlot) {
  if (suspendPointSlot >= 1) {
    return true;
  }

  spdlog::error("Refusing suspend point slot {} for {} save slot {}: suspend point slots count from 1",
                suspendPointSlot, contentHash, saveSlot);
  return false;
}
} // namespace

SaveManager::SaveManager(const std::string &saveDirectory) : m_paths(saveDirectory, DEFAULT_PROFILE_ID) {
  moveOldLayoutIntoProfile();
}

SaveManager::~SaveManager() = default;

std::vector<SavefileInfo> SaveManager::getSaveFileInfoList(const std::string &contentHash) const {
  std::vector<SavefileInfo> result;

  for (auto saveSlot = 1; saveSlot <= 8; ++saveSlot) {
    const auto saveFile = m_paths.getSaveFile(contentHash, saveSlot);

    if (std::error_code ec; !fs::exists(saveFile, ec)) {
      result.emplace_back(SavefileInfo{.hasData = false, .saveSlot = saveSlot});
      continue;
    }

    SavefileInfo info;
    info.hasData = true;
    info.contentHash = contentHash;
    info.filePath = saveFile.string();
    info.saveSlot = saveSlot;

    if (const auto metadata = readSaveMetadata(m_paths.getSaveMetadataFile(contentHash, saveSlot))) {
      info.savefileMd5 = metadata->md5;
      info.lastModifiedAt = metadata->modifiedAt;
    }

    result.emplace_back(info);
  }

  return result;
}

std::future<bool> SaveManager::writeSaveData(const std::string &contentHash, int saveSlot, const Savefile &saveData) {
  return std::async(std::launch::async, [paths = m_paths, contentHash, saveSlot, saveData] {
    const auto bytes = saveData.getSaveRamData();
    const auto savefileMd5 = detail::Md5::hash(bytes.data(), bytes.size());
    const auto saveFile = paths.getSaveFile(contentHash, saveSlot);
    const auto metadataFile = paths.getSaveMetadataFile(contentHash, saveSlot);
    const auto recorded = readSaveMetadata(metadataFile).value_or(SaveMetadata{});

    if (hasSameBytes(saveFile, bytes)) {
      if (recorded.md5 == savefileMd5) {
        return true;
      }

      const auto fileTime = fileMtimeMs(saveFile);
      const SaveMetadata metadata{.uuid = keepOrMakeUuid(recorded.uuid),
                                  .md5 = savefileMd5,
                                  .createdAt = keepTimeOr(recorded.createdAt, fileTime),
                                  .modifiedAt = keepTimeOr(recorded.modifiedAt, fileTime)};

      if (!writeSaveMetadata(metadataFile, metadata)) {
        spdlog::warn("Could not record the md5 of the savefile for {} slot {}", contentHash, saveSlot);
      }

      return true;
    }

    spdlog::info("Writing updated savefile for {} slot {}", contentHash, saveSlot);

    std::error_code mkEc;
    fs::create_directories(saveFile.parent_path(), mkEc);
    if (mkEc) {
      spdlog::error("Failed to create save directory for {} slot {}: {}", contentHash, saveSlot, mkEc.message());
      return false;
    }

    if (!util::writeAtomic(saveFile, bytes.data(), bytes.size())) {
      spdlog::error("Failed to write savefile for {} slot {}", contentHash, saveSlot);
      return false;
    }

    const auto now = nowMs();
    const SaveMetadata metadata{.uuid = keepOrMakeUuid(recorded.uuid),
                                .md5 = savefileMd5,
                                .createdAt = keepTimeOr(recorded.createdAt, now),
                                .modifiedAt = now};

    if (!writeSaveMetadata(metadataFile, metadata)) {
      spdlog::warn("Savefile written but its metadata wasn't for {} slot {}", contentHash, saveSlot);
    }

    return true;
  });
}

std::optional<Savefile> SaveManager::readSaveData(const std::string &contentHash, int saveSlot) const {
  const auto saveFile = m_paths.getSaveFile(contentHash, saveSlot);

  if (std::error_code ec; !fs::exists(saveFile, ec)) {
    return std::nullopt;
  }

  spdlog::info("[SaveDataService] Reading from save file: {}", saveFile.string());

  std::ifstream saveFileStream(saveFile, std::ios::binary);
  const auto size = fs::file_size(saveFile);
  std::vector<char> data(size);
  saveFileStream.read(data.data(), static_cast<std::streamsize>(size));
  saveFileStream.close();

  return Savefile(data);
}

void SaveManager::writeSuspendPoint(const std::string &contentHash, int saveSlot, int suspendPointSlot,
                                    const SuspendPoint &suspendPoint) {
  if (!isSuspendPointSlot(contentHash, saveSlot, suspendPointSlot)) {
    return;
  }

  writeSuspendPointToDisk(contentHash, saveSlot, suspendPointSlot, suspendPoint);
  EventDispatcher::instance().publish(SuspendPointUpdatedEvent{contentHash, saveSlot, suspendPointSlot});
}

std::optional<SuspendPoint> SaveManager::readSuspendPoint(const std::string &contentHash, int saveSlot,
                                                          int suspendPointSlot) {
  if (!isSuspendPointSlot(contentHash, saveSlot, suspendPointSlot)) {
    return std::nullopt;
  }

  return readSuspendPointFromDisk(contentHash, saveSlot, suspendPointSlot);
}

void SaveManager::deleteSuspendPoint(const std::string &contentHash, const int saveSlot, const int suspendPointSlot) {
  if (!isSuspendPointSlot(contentHash, saveSlot, suspendPointSlot)) {
    return;
  }

  deleteSuspendPointFromDisk(contentHash, saveSlot, suspendPointSlot);
  EventDispatcher::instance().publish(SuspendPointDeletedEvent{contentHash, saveSlot, suspendPointSlot});
}

bool SaveManager::transferSaves(const std::string &fromContentHash, const std::string &toContentHash) {
  if (fromContentHash.empty() || toContentHash.empty() || fromContentHash == toContentHash) {
    return false;
  }

  const auto source = m_paths.getGameDirectory(fromContentHash);

  if (std::error_code ec; !fs::exists(source, ec)) {
    return false;
  }

  return mergeFolder(source, m_paths.getGameDirectory(toContentHash));
}

std::string SaveManager::getSaveDirectory() const { return m_paths.getSaveDirectory().string(); }

std::string SaveManager::getSharedCoreSaveDirectory() const {
  const auto dir = m_paths.getSharedCoreDirectory();

  std::error_code ec;
  fs::create_directories(dir, ec);
  if (ec) {
    spdlog::error("Failed to create shared core save directory {}: {}", dir.string(), ec.message());
  }

  return dir.string();
}

void SaveManager::setSaveDirectory(const std::string &saveDirectory) {
  const auto stripped = stripFileUrl(saveDirectory);
  if (stripped == getSaveDirectory()) {
    return;
  }

  m_paths = SavePaths(stripped, DEFAULT_PROFILE_ID);
  moveOldLayoutIntoProfile();
}

void SaveManager::moveOldLayoutIntoProfile() {
  std::vector<std::string> contentHashes;

  std::error_code ec;
  for (const auto &entry : fs::directory_iterator(m_paths.getSaveDirectory(), ec)) {
    if (entry.is_directory(ec) && isOldSave(entry.path())) {
      contentHashes.push_back(entry.path().filename().string());
    }
  }

  for (const auto &contentHash : contentHashes) {
    spdlog::info("Moving saves for {} into profile folder {}", contentHash, m_paths.getProfileDirectory().string());
    mergeFolder(m_paths.getSaveDirectory() / contentHash, m_paths.getGameDirectory(contentHash));
    addMissingMetadata(m_paths, contentHash);
  }
}

void SaveManager::writeSuspendPointToDisk(const std::string &contentHash, int saveSlot, int suspendPointSlot,
                                          const SuspendPoint &suspendPoint) {
  if (suspendPoint.locked) {
    spdlog::warn("Trying to write locked suspend point for entry with content "
                 "hash {} and suspend point slot {}",
                 contentHash, suspendPointSlot);
    return;
  }

  std::error_code mkEc;
  fs::create_directories(m_paths.getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot), mkEc);
  if (mkEc) {
    return;
  }

  if (!util::writeAtomic(m_paths.getSuspendPointStateFile(contentHash, saveSlot, suspendPointSlot),
                         suspendPoint.state.data(), suspendPoint.state.size())) {
    spdlog::error("Could not write suspend point to disk");
    return;
  }

  const auto screenshotFile = m_paths.getScreenshotFile(contentHash, saveSlot, suspendPointSlot);
  if (suspendPoint.image.isNull()) {
    std::error_code ec;
    fs::remove(screenshotFile, ec);
  } else if (!util::writeAtomic(screenshotFile, suspendPoint.image.pngData.data(), suspendPoint.image.pngData.size())) {
    spdlog::warn("Could not save suspend point image");
  }

  const auto rcheevosFile = m_paths.getRcheevosStateFile(contentHash, saveSlot, suspendPointSlot);
  if (suspendPoint.retroachievementsState.empty()) {
    std::error_code ec;
    fs::remove(rcheevosFile, ec);
  } else if (!util::writeAtomic(rcheevosFile, suspendPoint.retroachievementsState.data(),
                                suspendPoint.retroachievementsState.size())) {
    spdlog::error("Could not write rcheevos state to disk");
    return;
  }

  const auto metadataFile = m_paths.getSuspendPointMetadataFile(contentHash, saveSlot, suspendPointSlot);
  const auto recorded = readPointMetadata(metadataFile).value_or(PointMetadata{});
  const auto now = nowMs();
  const PointMetadata metadata{.uuid = keepOrMakeUuid(recorded.uuid),
                               .md5 = detail::Md5::hash(suspendPoint.state.data(), suspendPoint.state.size()),
                               .locked = false,
                               .createdAt = keepTimeOr(recorded.createdAt, now),
                               .modifiedAt = now};

  if (!writePointMetadata(metadataFile, metadata)) {
    spdlog::warn("Suspend point written but its metadata wasn't for {} save slot {} suspend point slot {}", contentHash,
                 saveSlot, suspendPointSlot);
  }
}

std::optional<SuspendPoint> SaveManager::readSuspendPointFromDisk(const std::string &contentHash, int saveSlot,
                                                                  int suspendPointSlot) const {
  const auto stateFile = m_paths.getSuspendPointStateFile(contentHash, saveSlot, suspendPointSlot);
  if (std::error_code ec; !fs::exists(stateFile, ec)) {
    return std::nullopt;
  }

  std::vector<uint8_t> data;
  {
    std::ifstream in(stateFile, std::ios::binary);
    const auto size = fs::file_size(stateFile);
    data.resize(size);
    in.read(reinterpret_cast<char *>(data.data()), static_cast<std::streamsize>(size));
  }

  firelight::Image image;
  if (const auto imagePath = m_paths.getScreenshotFile(contentHash, saveSlot, suspendPointSlot);
      fs::exists(imagePath)) {
    std::ifstream in(imagePath, std::ios::binary);
    const auto size = fs::file_size(imagePath);
    image.pngData.resize(size);
    in.read(reinterpret_cast<char *>(image.pngData.data()), static_cast<std::streamsize>(size));
  }

  std::vector<uint8_t> rcheevosData;
  if (const auto rcheevosPath = m_paths.getRcheevosStateFile(contentHash, saveSlot, suspendPointSlot);
      fs::exists(rcheevosPath)) {
    std::ifstream in(rcheevosPath, std::ios::binary);
    const auto size = fs::file_size(rcheevosPath);
    rcheevosData.resize(size);
    in.read(reinterpret_cast<char *>(rcheevosData.data()), static_cast<std::streamsize>(size));
  }

  const auto metadata = readPointMetadata(m_paths.getSuspendPointMetadataFile(contentHash, saveSlot, suspendPointSlot))
                            .value_or(PointMetadata{});

  return SuspendPoint{
      .state = data,
      .retroachievementsState = rcheevosData,
      .timestamp = metadata.modifiedAt,
      .image = image,
      .locked = metadata.locked,
  };
}

void SaveManager::deleteSuspendPointFromDisk(const std::string &contentHash, int saveSlot, int suspendPointSlot) {
  const auto dir = m_paths.getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot);

  if (std::error_code ec; !fs::exists(dir, ec)) {
    return;
  }

  spdlog::debug("Deleting suspend point from disk");

  std::error_code ec;
  fs::remove(m_paths.getSuspendPointStateFile(contentHash, saveSlot, suspendPointSlot), ec);
  fs::remove(m_paths.getScreenshotFile(contentHash, saveSlot, suspendPointSlot), ec);
  fs::remove(m_paths.getRcheevosStateFile(contentHash, saveSlot, suspendPointSlot), ec);
  fs::remove(m_paths.getSuspendPointMetadataFile(contentHash, saveSlot, suspendPointSlot), ec);
  fs::remove(dir, ec);
}
} // namespace firelight::saves

#include <firelight/saves/save_paths.hpp>

#include <utility>

namespace fs = std::filesystem;

namespace firelight::saves {

SavePaths::SavePaths(fs::path saveDirectory, std::string profileId)
    : m_saveDirectory(std::move(saveDirectory)), m_profileId(std::move(profileId)) {}

fs::path SavePaths::getSaveDirectory() const { return m_saveDirectory; }

fs::path SavePaths::getProfileDirectory() const { return m_saveDirectory / m_profileId; }

fs::path SavePaths::getSharedCoreDirectory() const { return m_saveDirectory / "shared"; }

fs::path SavePaths::getGameDirectory(const std::string &contentHash) const {
  return getProfileDirectory() / contentHash;
}

fs::path SavePaths::getSlotDirectory(const std::string &contentHash, const int saveSlot) const {
  return getGameDirectory(contentHash) / ("slot" + std::to_string(saveSlot));
}

fs::path SavePaths::getSaveFile(const std::string &contentHash, const int saveSlot) const {
  return getSlotDirectory(contentHash, saveSlot) / "savefile.srm";
}

fs::path SavePaths::getSaveMetadataFile(const std::string &contentHash, const int saveSlot) const {
  return getSlotDirectory(contentHash, saveSlot) / "save-meta.json";
}

fs::path SavePaths::getSuspendPointDirectory(const std::string &contentHash, const int saveSlot,
                                             const int suspendPointSlot) const {
  return getSlotDirectory(contentHash, saveSlot) / "suspendpoints" / ("slot" + std::to_string(suspendPointSlot));
}

fs::path SavePaths::getSuspendPointStateFile(const std::string &contentHash, const int saveSlot,
                                             const int suspendPointSlot) const {
  return getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot) / "suspendpoint.state";
}

fs::path SavePaths::getScreenshotFile(const std::string &contentHash, const int saveSlot,
                                      const int suspendPointSlot) const {
  return getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot) / "screenshot.png";
}

fs::path SavePaths::getRcheevosStateFile(const std::string &contentHash, const int saveSlot,
                                         const int suspendPointSlot) const {
  return getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot) / "rcheevos.state";
}

fs::path SavePaths::getSuspendPointMetadataFile(const std::string &contentHash, const int saveSlot,
                                                const int suspendPointSlot) const {
  return getSuspendPointDirectory(contentHash, saveSlot, suspendPointSlot) / "point-meta.json";
}

} // namespace firelight::saves

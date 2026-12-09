#pragma once

#include <filesystem>
#include <string>

namespace firelight::saves {

/// The profile every save belongs to until there are profiles
constexpr auto DEFAULT_PROFILE_ID = "default";

/// Builds every folder and file path in a save directory for one profile
class SavePaths {
public:
  SavePaths(std::filesystem::path saveDirectory, std::string profileId);

  [[nodiscard]] std::filesystem::path getSaveDirectory() const;

  [[nodiscard]] std::filesystem::path getProfileDirectory() const;

  [[nodiscard]] std::filesystem::path getSharedCoreDirectory() const;

  [[nodiscard]] std::filesystem::path getGameDirectory(const std::string &contentHash) const;

  [[nodiscard]] std::filesystem::path getSlotDirectory(const std::string &contentHash, int saveSlot) const;

  [[nodiscard]] std::filesystem::path getSaveFile(const std::string &contentHash, int saveSlot) const;

  [[nodiscard]] std::filesystem::path getSaveMetadataFile(const std::string &contentHash, int saveSlot) const;

  [[nodiscard]] std::filesystem::path getSuspendPointDirectory(const std::string &contentHash, int saveSlot,
                                                               int suspendPointSlot) const;

  [[nodiscard]] std::filesystem::path getSuspendPointStateFile(const std::string &contentHash, int saveSlot,
                                                               int suspendPointSlot) const;

  [[nodiscard]] std::filesystem::path getScreenshotFile(const std::string &contentHash, int saveSlot,
                                                        int suspendPointSlot) const;

  [[nodiscard]] std::filesystem::path getRcheevosStateFile(const std::string &contentHash, int saveSlot,
                                                           int suspendPointSlot) const;

  [[nodiscard]] std::filesystem::path getSuspendPointMetadataFile(const std::string &contentHash, int saveSlot,
                                                                  int suspendPointSlot) const;

private:
  std::filesystem::path m_saveDirectory;
  std::string m_profileId;
};

} // namespace firelight::saves

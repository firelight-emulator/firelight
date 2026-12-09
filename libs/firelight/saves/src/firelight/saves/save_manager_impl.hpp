#pragma once

#include "save_paths.hpp"

#include <firelight/saves/isave_manager.hpp>

#include <string>

namespace firelight::saves {

/// Keeps save RAM and suspend points as files in the save directory, each with a metadata file next to it
class SaveManager final : public ISaveManager {
public:
  explicit SaveManager(const std::string &saveDirectory);
  ~SaveManager() override;

  [[nodiscard]] std::vector<SavefileInfo> getSaveFileInfoList(const std::string &contentHash) const override;

  /// Writes save RAM and its metadata on another thread, skipping the write when the save file already holds it
  std::future<bool> writeSaveData(const std::string &contentHash, int saveSlot, const Savefile &saveData) override;

  [[nodiscard]] std::optional<Savefile> readSaveData(const std::string &contentHash, int saveSlot) const override;

  void writeSuspendPoint(const std::string &contentHash, int saveSlot, int suspendPointSlot,
                         const SuspendPoint &suspendPoint) override;

  std::optional<SuspendPoint> readSuspendPoint(const std::string &contentHash, int saveSlot,
                                               int suspendPointSlot) override;

  void deleteSuspendPoint(const std::string &contentHash, int saveSlot, int suspendPointSlot) override;

  /// Moves one game's saves to another content hash, keeping any slot the other already has
  bool transferSaves(const std::string &fromContentHash, const std::string &toContentHash) override;

  /// The save directory
  [[nodiscard]] std::string getSaveDirectory() const override;

  /// The folder cores write their own save files to, created if missing
  [[nodiscard]] std::string getSharedCoreSaveDirectory() const override;

  void setSaveDirectory(const std::string &saveDirectory) override;

private:
  /// Moves saves kept directly in the save directory into the default profile, giving each one metadata
  void moveOldLayoutIntoProfile();

  /// Writes a suspend point's files, then its metadata
  void writeSuspendPointToDisk(const std::string &contentHash, int saveSlot, int suspendPointSlot,
                               const SuspendPoint &suspendPoint);

  [[nodiscard]] std::optional<SuspendPoint> readSuspendPointFromDisk(const std::string &contentHash, int saveSlot,
                                                                     int suspendPointSlot) const;

  void deleteSuspendPointFromDisk(const std::string &contentHash, int saveSlot, int suspendPointSlot);

  SavePaths m_paths;
};
} // namespace firelight::saves

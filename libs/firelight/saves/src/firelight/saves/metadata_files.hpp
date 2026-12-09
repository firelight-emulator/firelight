#pragma once

#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>

namespace firelight::saves {

/// The version written into every metadata file
constexpr int METADATA_VERSION = 1;

/// What save-meta.json holds about a save slot's save RAM
struct SaveMetadata {
  std::string uuid;
  std::string md5;
  int64_t createdAt = 0;
  int64_t modifiedAt = 0;

  bool operator==(const SaveMetadata &) const = default;
};

/// What point-meta.json holds about a suspend point
struct PointMetadata {
  std::string uuid;
  std::string md5;
  bool locked = false;
  int64_t createdAt = 0;
  int64_t modifiedAt = 0;

  bool operator==(const PointMetadata &) const = default;
};

/// Reads a save-meta.json, or nothing when it's missing or unreadable
std::optional<SaveMetadata> readSaveMetadata(const std::filesystem::path &file);

/// Writes a save-meta.json and returns whether it worked
bool writeSaveMetadata(const std::filesystem::path &file, const SaveMetadata &metadata);

/// Reads a point-meta.json, or nothing when it's missing or unreadable
std::optional<PointMetadata> readPointMetadata(const std::filesystem::path &file);

/// Writes a point-meta.json and returns whether it worked
bool writePointMetadata(const std::filesystem::path &file, const PointMetadata &metadata);

} // namespace firelight::saves

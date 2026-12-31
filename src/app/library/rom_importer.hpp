#pragma once

#include "rom_file_info.hpp"
#include "user_library.hpp"

#include <QFileInfo>
#include <optional>
#include <vector>

namespace firelight::library {

enum class KnownFiles { Skip, Rehash };

struct ArchiveImport {
  int gamesFound = 0;
  std::vector<RomFileInfo> imported;
};

class RomImporter {
public:
  explicit RomImporter(IUserLibrary &library) : m_library(library) {}

  static bool isArchive(const QFileInfo &file);
  static bool isRom(const QFileInfo &file);

  std::optional<RomFileInfo> importRom(const QFileInfo &file, KnownFiles knownFiles) const;
  ArchiveImport importArchive(const QFileInfo &file, KnownFiles knownFiles) const;

private:
  bool store(RomFileInfo &romInfo) const;

  IUserLibrary &m_library;
};

} // namespace firelight::library

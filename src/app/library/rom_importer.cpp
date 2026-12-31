#include "rom_importer.hpp"

#include "rom_file.hpp"

#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>

#include <archive.h>
#include <archive_entry.h>
#include <memory>
#include <spdlog/spdlog.h>

namespace firelight::library {

namespace {
bool isRomExtension(const QString &extension) {
  return platforms::platformIdForExtension(extension.toLower().toStdString()) != platforms::PLATFORM_ID_UNKNOWN;
}

RomFileInfo toRomFileInfo(RomFile &romFile) {
  return RomFileInfo{.m_fileSizeBytes = romFile.getFileSizeBytes(),
                     .m_filePath = romFile.getFilePath().toStdString(),
                     .m_fileMd5 = romFile.getFileMd5().toStdString(),
                     .m_fileCrc32 = ":)",
                     .m_inArchive = romFile.inArchive(),
                     .m_archivePathName = romFile.getArchivePathName().toStdString(),
                     .m_platformId = romFile.getPlatformId(),
                     .m_contentHash = romFile.getContentHash().toStdString()};
}

QString pathOnDisk(const RomFileInfo &romInfo) {
  return QString::fromStdString(romInfo.m_inArchive ? romInfo.m_archivePathName : romInfo.m_filePath);
}
} // namespace

bool RomImporter::isArchive(const QFileInfo &file) {
  const auto extension = file.suffix().toLower();
  return extension == "zip" || extension == "7z" || extension == "tar" || extension == "rar";
}

bool RomImporter::isRom(const QFileInfo &file) { return isRomExtension(file.suffix()); }

std::optional<RomFileInfo> RomImporter::importRom(const QFileInfo &file, const KnownFiles knownFiles) const {
  if (knownFiles == KnownFiles::Skip) {
    if (auto known = m_library.getRomFileWithPathAndSize(file.filePath(), file.size(), false)) {
      spdlog::debug("Skipping known file: {}", file.filePath().toStdString());
      return known;
    }
  }

  auto romFile = RomFile(file.filePath());
  if (!romFile.isValid()) {
    return std::nullopt;
  }

  auto romInfo = toRomFileInfo(romFile);
  return store(romInfo) ? std::optional(romInfo) : std::nullopt;
}

ArchiveImport RomImporter::importArchive(const QFileInfo &file, const KnownFiles knownFiles) const {
  ArchiveImport result;

  const std::unique_ptr<archive, decltype(&archive_read_free)> reader(archive_read_new(), &archive_read_free);
  archive_read_support_filter_all(reader.get());
  archive_read_support_format_all(reader.get());

  if (archive_read_open_filename(reader.get(), file.filePath().toStdString().c_str(), 10240) != ARCHIVE_OK) {
    return result;
  }

  archive_entry *entry;
  while (archive_read_next_header(reader.get(), &entry) == ARCHIVE_OK) {
    const auto size = archive_entry_size(entry);
    // Null when the name can't be represented in the current locale
    const auto *entryPath = archive_entry_pathname(entry);
    if (size <= 0 || entryPath == nullptr) {
      continue;
    }

    const auto entryPathName = QString::fromUtf8(entryPath);
    if (!isRomExtension(QFileInfo(entryPathName).suffix())) {
      continue;
    }

    ++result.gamesFound;

    if (knownFiles == KnownFiles::Skip) {
      if (auto known = m_library.getRomFileWithPathAndSize(entryPathName, size, true)) {
        spdlog::debug("Skipping known file: {}", entryPathName.toStdString());
        result.imported.push_back(*known);
        continue;
      }
    }

    std::vector<char> bytes(size);
    if (archive_read_data(reader.get(), bytes.data(), bytes.size()) != size) {
      spdlog::warn("Could not read {} in {}", entryPathName.toStdString(), file.filePath().toStdString());
      continue;
    }

    auto romFile = RomFile(entryPathName, bytes.data(), bytes.size(), file.filePath());
    if (!romFile.isValid()) {
      continue;
    }

    auto romInfo = toRomFileInfo(romFile);
    if (store(romInfo)) {
      result.imported.push_back(romInfo);
    }
  }

  return result;
}

bool RomImporter::store(RomFileInfo &romInfo) const {
  // The library allows one row per path, and for a ROM in an archive that is only its path inside the archive
  if (const auto known = m_library.getRomFileWithPath(QString::fromStdString(romInfo.m_filePath))) {
    const auto sameFile = pathOnDisk(*known) == pathOnDisk(romInfo);
    const auto sameContent = known->m_contentHash == romInfo.m_contentHash;

    if (!sameFile && !sameContent && QFileInfo::exists(pathOnDisk(*known))) {
      spdlog::warn("Can't add {} from {}: the library already has a file by that name from {}", romInfo.m_filePath,
                   pathOnDisk(romInfo).toStdString(), pathOnDisk(*known).toStdString());
      return false;
    }

    const auto unchanged =
        sameFile ? known->m_fileSizeBytes == romInfo.m_fileSizeBytes : QFileInfo::exists(pathOnDisk(*known));
    if (sameContent && unchanged) {
      romInfo = *known;
      return true;
    }

    m_library.deleteRomFile(known->m_id);
  }

  return m_library.create(romInfo);
}

} // namespace firelight::library

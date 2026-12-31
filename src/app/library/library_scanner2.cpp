#include "library_scanner2.hpp"
#include "rom_importer.hpp"
#include <QtConcurrent>
#include <qdiriterator.h>
#include <spdlog/spdlog.h>

#include <zlib.h>

namespace firelight::library {
LibraryScanner2::LibraryScanner2(IUserLibrary &library) : m_library(library) {
  m_threadPool.setMaxThreadCount(1);
  for (const auto &dir : m_library.getWatchedDirectories()) {
    watchPath(dir.path);
  }

  m_scanTimer.setInterval(1000);
  m_scanTimer.setSingleShot(true);
  m_scanTimer.callOnTimeout([&] { startScan(); });

  connect(&m_watcher, &QFileSystemWatcher::directoryChanged,
          [&](const QString &path) {
            queueScan(path);
            m_scanTimer.start(); // TODO This might need to be restart
          });
}

LibraryScanner2::~LibraryScanner2() {
  m_shuttingDown = true;
  m_threadPool.waitForDone();
}

void LibraryScanner2::watchPath(const QString &path) {
  m_watcher.addPath(path);
}
void LibraryScanner2::removePath(const QString &path) {
  m_watcher.removePath(path);
}

void LibraryScanner2::setScanningSuspended(const bool suspended) {
  const auto wasSuspended = m_suspended.exchange(suspended);
  if (wasSuspended && !suspended) {
    QMetaObject::invokeMethod(this, [this] { scanAll(); }, Qt::QueuedConnection);
  }
}

QFuture<bool> LibraryScanner2::startScan() {
  // One already running may be past its last look at the queue, so only one still waiting to run can cover this
  if (m_suspended || m_scanWaiting.exchange(true)) {
    return QtConcurrent::run([] { return false; });
  }

  return QtConcurrent::run(&m_threadPool, [this] {
    QThread::currentThread()->setPriority(QThread::NormalPriority);
    m_scanWaiting = false;
    m_scanRunning = true;
    emit scanningChanged();

    while (!m_suspended) {
      const auto nextDirectory = getNextDirectory();
      if (!nextDirectory) {
        break;
      }

      scanDirectory(nextDirectory.value());

      spdlog::debug("Finished scanning directory: {}",
                    nextDirectory.value().toStdString());
    }

    // m_library.doStuffWithRunConfigurations();
    auto allRoms = m_library.getRomFiles();
    for (auto &romFile : allRoms) {
      auto filePath = romFile.m_filePath;
      if (romFile.m_inArchive) {
        filePath = romFile.m_archivePathName;
      }

      if (!QFileInfo::exists(QString::fromStdString(filePath))) {
        spdlog::debug("Removing missing file: {}", filePath);
        m_library.deleteRomFile(romFile.m_id);
      }
    }

    m_scanRunning = false;
    emit scanFinished();
    emit scanningChanged();
    spdlog::info("Scan complete");
    return true;
  });
}

void LibraryScanner2::scanAll() {
  for (const auto &dir : m_library.getWatchedDirectories()) {
    queueScan(dir.path);
  }
  startScan();
}

void LibraryScanner2::queueScan(const QString &path) {
  m_pathQueueLock.lockForWrite();
  if (m_scanQueuedByPath.contains(path) && m_scanQueuedByPath[path]) {
    m_pathQueueLock.unlock();
    return;
  }

  m_scanQueuedByPath[path] = true;
  m_pathQueue.enqueue(path);
  m_pathQueueLock.unlock();
}

std::optional<QString> LibraryScanner2::getNextDirectory() {
  m_pathQueueLock.lockForRead();
  if (!m_pathQueue.isEmpty()) {
    auto nextDirectory = m_pathQueue.dequeue();

    m_scanQueuedByPath[nextDirectory] = false;
    m_pathQueueLock.unlock();
    return {nextDirectory};
  }

  m_pathQueueLock.unlock();
  return std::nullopt;
}

void LibraryScanner2::scanDirectory(const QString &path) {
  QDirIterator iter(path, QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);

  auto dirInfo = QFileInfo(path);
  spdlog::debug("Scanning directory: {} (last modified: {})",
                dirInfo.filePath().toStdString(),
                dirInfo.lastModified().toString().toStdString());

  const RomImporter importer(m_library);

  // get directory info
  // if last modified is the same, skip

  while (iter.hasNext()) {
    if (m_shuttingDown || m_suspended) {
      return;
    }

    if (pathIsQueued(path)) {
      return;
    }

    const auto fileInfo = iter.nextFileInfo();
    if (fileInfo.isDir()) {
      queueScan(fileInfo.filePath());
      continue;
    }

    if (fileInfo.size() > 1024 * 1024 * 1024) {
      spdlog::info("Skipping large file: {}",
                   fileInfo.filePath().toStdString());
      continue;
    }

    if (RomImporter::isArchive(fileInfo)) {
      importer.importArchive(fileInfo, KnownFiles::Skip);
      continue;
    }

    const auto extension = fileInfo.suffix().toLower();
    if (extension == "ips" || extension == "bps" || extension == "ups" ||
        extension == "mod") {

      QFile file(fileInfo.filePath());
      if (!file.open(QIODevice::ReadOnly)) {
        spdlog::error("Failed to open patch file: {}",
                      fileInfo.filePath().toStdString());
        continue;
      }

      auto bytes = file.readAll();

      auto md5 =
          QCryptographicHash::hash(bytes, QCryptographicHash::Algorithm::Md5)
              .toHex();

      const auto crc = crc32(0L, nullptr, 0);
      auto fileCrc32 = QString::number(crc32(
          crc, reinterpret_cast<const Bytef *>(bytes.data()), bytes.size()));

      auto patch = PatchFile{};
      patch.m_filePath = fileInfo.filePath().toStdString();
      patch.m_fileSize = fileInfo.size();
      patch.m_fileMd5 = md5.toStdString();
      patch.m_fileCrc32 = fileCrc32.toStdString();
      patch.m_inArchive = false;

      m_library.create(patch);

      spdlog::debug("Skipping patch file for now: {}",
                    fileInfo.filePath().toStdString());

      file.close();
      continue;
      // Get md5 of the file
      // Do we recognize the md5? If so, we know what the md5 (contentID?) of
      // the target rom file is If we don't recognize the md5, there's nothing
      // we can do
    }

    if (RomImporter::isRom(fileInfo)) {
      importer.importRom(fileInfo, KnownFiles::Skip);
    }

    // metadata scan:
    // for each entry

    // look up firelight content id using content hash
    // that gets us release year, description... etc.

    // then look up at retroachievements using content hash
    // to do that we need a db table with the mapping
    // that gets us image
  }
}

bool LibraryScanner2::pathIsQueued(const QString &path) {
  m_pathQueueLock.lockForRead();
  const auto result = m_scanQueuedByPath[path];
  m_pathQueueLock.unlock();
  return result;
}

} // namespace firelight::library

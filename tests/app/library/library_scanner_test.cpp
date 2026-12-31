#include "../../mocks/mock_library.hpp"
#include <firelight/platforms/platform_id.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QEventLoop>
#include <QFile>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <archive.h>
#include <archive_entry.h>
#include <atomic>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <library/library_scanner2.hpp>
#include <library/sqlite_user_library.hpp>
#include <memory>
#include <string>

namespace firelight::library {

namespace {
QByteArray romBytes(const int size, const char seed) {
  QByteArray b(size, Qt::Uninitialized);

  for (int i = 0; i < size; ++i) {
    b[i] = static_cast<char>((i * 31 + seed) & 0xFF);
  }

  return b;
}

void writeFile(const QString &path, const QByteArray &bytes) {
  QFile f(path);
  ASSERT_TRUE(f.open(QIODevice::WriteOnly));
  ASSERT_EQ(f.write(bytes), bytes.size());
}
} // namespace

class LibraryScannerTest : public testing::Test {
protected:
  QTemporaryDir tempDir;
  QTemporaryDir m_dataDir;
  std::unique_ptr<SqliteUserLibrary> m_library;

  void SetUp() override {
    ASSERT_TRUE(tempDir.isValid());
    ASSERT_TRUE(m_dataDir.isValid());
    QCoreApplication::setOrganizationName("firelight-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dataDir.path());
    // Each thread opens its own connection, so the scanner wouldn't see a :memory: database
    m_library = std::make_unique<SqliteUserLibrary>(m_dataDir.filePath("library.db"), "");
  }

  void TearDown() override {
    m_library.reset();
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QCoreApplication::setOrganizationName({});
  }

  QString path(const QString &rel) const { return tempDir.filePath(rel); }

  void scanTempDir() {
    WatchedDirectory dir{.path = tempDir.path()};
    ASSERT_TRUE(m_library->create(dir));

    LibraryScanner2 scanner(*m_library);
    auto finished = false;
    QEventLoop loop;
    QObject::connect(&scanner, &LibraryScanner2::scanFinished, &loop, [&] {
      finished = true;
      loop.quit();
    });
    QTimer::singleShot(20000, &loop, &QEventLoop::quit);
    scanner.scanAll();
    loop.exec();
    ASSERT_TRUE(finished) << "the scan never finished";
  }

  std::string makeZipWithRom(const QString &zipName, const std::string &entry, const QByteArray &bytes) const {
    const std::string zipPath = path(zipName).toStdString();
    archive *a = archive_write_new();
    archive_write_set_format_zip(a);
    EXPECT_EQ(archive_write_open_filename(a, zipPath.c_str()), ARCHIVE_OK);
    archive_entry *e = archive_entry_new();
    archive_entry_set_pathname(e, entry.c_str());
    archive_entry_set_size(e, bytes.size());
    archive_entry_set_filetype(e, AE_IFREG);
    archive_entry_set_perm(e, 0644);
    archive_write_header(a, e);
    archive_write_data(a, bytes.constData(), bytes.size());
    archive_entry_free(e);
    archive_write_close(a);
    archive_write_free(a);
    return zipPath;
  }
};

TEST_F(LibraryScannerTest, DetectsCartridgesRecursively) {
  writeFile(path("game.gb"), romBytes(1024, 1));
  ASSERT_TRUE(QDir(tempDir.path()).mkpath("sub"));
  writeFile(path("sub/other.gb"), romBytes(1024, 2));
  writeFile(path("notes.txt"), QByteArray("not a rom"));

  scanTempDir();

  const auto files = m_library->getRomFiles();
  ASSERT_EQ(files.size(), 2u);

  for (const auto &f : files) {
    EXPECT_EQ(f.m_platformId, platforms::PLATFORM_ID_GAMEBOY);
    EXPECT_FALSE(f.m_inArchive);
    EXPECT_FALSE(f.m_filePath.ends_with("notes.txt"));
  }
}

TEST_F(LibraryScannerTest, DetectsRomInsideArchive) {
  const std::string zipPath = makeZipWithRom("games.zip", "inner.gb", romBytes(1500, 9));

  scanTempDir();

  const auto files = m_library->getRomFiles();
  ASSERT_EQ(files.size(), 1u);
  EXPECT_TRUE(files[0].m_inArchive);
  EXPECT_EQ(files[0].m_filePath, "inner.gb");
  EXPECT_EQ(files[0].m_archivePathName, zipPath);
  EXPECT_EQ(files[0].m_platformId, platforms::PLATFORM_ID_GAMEBOY);
}

TEST_F(LibraryScannerTest, IgnoresUnknownAndPatchFiles) {
  writeFile(path("readme.txt"), QByteArray("hello"));
  writeFile(path("game.srm"), romBytes(256, 3));
  writeFile(path("hack.ips"), QByteArray("PATCHEOF"));

  scanTempDir();

  EXPECT_TRUE(m_library->getRomFiles().empty());
}

TEST_F(LibraryScannerTest, ScansOnlyOnceResumedWhenSuspended) {
  writeFile(path("game.gb"), romBytes(1024, 1));
  WatchedDirectory dir{.path = tempDir.path()};
  ASSERT_TRUE(m_library->create(dir));

  LibraryScanner2 scanner(*m_library);
  QEventLoop loop;
  QObject::connect(&scanner, &LibraryScanner2::scanFinished, &loop, &QEventLoop::quit);

  scanner.setScanningSuspended(true);
  scanner.scanAll();
  QTimer::singleShot(300, &loop, &QEventLoop::quit);
  loop.exec();
  EXPECT_TRUE(m_library->getRomFiles().empty());

  scanner.setScanningSuspended(false);
  QTimer::singleShot(20000, &loop, &QEventLoop::quit);
  loop.exec();
  EXPECT_EQ(m_library->getRomFiles().size(), 1u);
}

TEST_F(LibraryScannerTest, AScanRequestedDuringTheMissingFileCheckStillRuns) {
  MockLibrary library;
  ON_CALL(library, getWatchedDirectories)
      .WillByDefault(testing::Return(std::vector{WatchedDirectory{.path = tempDir.path()}}));
  LibraryScanner2 scanner(library);
  std::atomic<int> checks = 0;
  ON_CALL(library, getRomFiles).WillByDefault([&] {
    if (++checks == 1) {
      scanner.scanAll();
    }

    return std::vector<RomFileInfo>{};
  });

  scanner.scanAll();

  QElapsedTimer timer;
  timer.start();
  while (checks < 2 && timer.elapsed() < 2000) {
    QCoreApplication::processEvents(QEventLoop::AllEvents, 20);
  }

  EXPECT_EQ(checks, 2);
}

} // namespace firelight::library

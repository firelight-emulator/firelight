#include <firelight/platforms/platform_id.hpp>

#include <QCoreApplication>
#include <QDir>
#include <QEventLoop>
#include <QFile>
#include <QFileInfo>
#include <QSettings>
#include <QTemporaryDir>
#include <QTimer>
#include <archive.h>
#include <archive_entry.h>
#include <cstring>
#include <gtest/gtest.h>
#include <library/library_scanner2.hpp>
#include <library/rom_file.hpp>
#include <library/sqlite_user_library.hpp>
#include <memory>
#include <string>
#include <vector>

namespace firelight::library {

namespace {
QByteArray genesisCartridgeBytes(const char *consoleName, const char seed) {
  QByteArray bytes(524288, Qt::Uninitialized);

  for (int i = 0; i < bytes.size(); ++i) {
    bytes[i] = static_cast<char>((i * 13 + seed) & 0xFF);
  }

  bytes.replace(0x100, static_cast<int>(std::strlen(consoleName)), consoleName);
  return bytes;
}

QByteArray romBytes(const int size, const char seed) {
  QByteArray bytes(size, Qt::Uninitialized);

  for (int i = 0; i < size; ++i) {
    bytes[i] = static_cast<char>((i * 31 + seed) & 0xFF);
  }

  return bytes;
}
} // namespace

class LibraryEndToEndTest : public testing::Test {
protected:
  QTemporaryDir m_tempDir;
  QTemporaryDir m_dataDir;
  std::unique_ptr<SqliteUserLibrary> m_library;
  std::unique_ptr<LibraryScanner2> m_scanner;

  void SetUp() override {
    ASSERT_TRUE(m_tempDir.isValid());
    ASSERT_TRUE(m_dataDir.isValid());
    QCoreApplication::setOrganizationName("firelight-tests");
    QSettings::setDefaultFormat(QSettings::IniFormat);
    QSettings::setPath(QSettings::IniFormat, QSettings::UserScope, m_dataDir.path());
    // Each thread opens its own connection, so the scanner wouldn't see a :memory: database
    m_library = std::make_unique<SqliteUserLibrary>(m_dataDir.filePath("library.db"), "");
    // A new scanner can reuse a dead thread's address, and with it a connection that no longer works
    m_scanner = std::make_unique<LibraryScanner2>(*m_library);
  }

  void TearDown() override {
    m_scanner.reset();
    m_library.reset();
    QSettings::setDefaultFormat(QSettings::NativeFormat);
    QCoreApplication::setOrganizationName({});
  }

  QString path(const QString &relative) const { return m_tempDir.filePath(relative); }

  void write(const QString &relative, const QByteArray &bytes) const {
    const QFileInfo info(path(relative));
    QDir().mkpath(info.absolutePath());
    QFile file(path(relative));
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(bytes), bytes.size());
  }

  void remove(const QString &relative) const { ASSERT_TRUE(QFile::remove(path(relative))); }

  void writeArchive(const QString &relative, const std::string &entryName, const QByteArray &bytes) const {
    const auto archivePath = path(relative).toStdString();
    archive *writer = archive_write_new();
    archive_write_set_format_zip(writer);
    ASSERT_EQ(archive_write_open_filename(writer, archivePath.c_str()), ARCHIVE_OK);

    archive_entry *entry = archive_entry_new();
    archive_entry_set_pathname(entry, entryName.c_str());
    archive_entry_set_size(entry, bytes.size());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_write_header(writer, entry);
    archive_write_data(writer, bytes.constData(), bytes.size());
    archive_entry_free(entry);
    archive_write_close(writer);
    archive_write_free(writer);
  }

  void scan() const {
    auto finished = false;
    QEventLoop loop;
    QObject::connect(m_scanner.get(), &LibraryScanner2::scanFinished, &loop, [&] {
      finished = true;
      loop.quit();
    });
    QTimer::singleShot(20000, &loop, &QEventLoop::quit);
    m_scanner->scanAll();
    loop.exec();
    ASSERT_TRUE(finished) << "the scan never finished";
  }

  void registerContentDirectory() const {
    WatchedDirectory directory{.path = m_tempDir.path()};
    ASSERT_TRUE(m_library->create(directory));
  }

  std::vector<Entry> entries() const { return m_library->getEntries(0, 0); }

  std::string shape() const {
    return std::to_string(entries().size()) + " entries, " + std::to_string(m_library->getRomFiles().size()) +
           " files, " + std::to_string(runConfigurationCount()) + " configs";
  }

  size_t runConfigurationCount() const {
    size_t total = 0;

    for (const auto &entry : entries()) {
      total += m_library->getRunConfigurations(entry.contentHash).size();
    }

    return total;
  }
};

TEST_F(LibraryEndToEndTest, ALooseRomOnDiskBecomesAVisibleEntry) {
  write("Tetris.gb", romBytes(32768, 3));
  registerContentDirectory();

  scan();

  ASSERT_EQ(entries().size(), 1u);
  const auto entry = entries().front();
  EXPECT_EQ(entry.displayName, "Tetris.gb");
  EXPECT_FALSE(entry.hidden);
  EXPECT_FALSE(entry.contentHash.isEmpty());
  EXPECT_EQ(entry.platformId, platforms::PLATFORM_ID_GAMEBOY);
  EXPECT_EQ(m_library->getRunConfigurations(entry.contentHash).size(), 1u);
}

TEST_F(LibraryEndToEndTest, RescanningChangesNothing) {
  write("Tetris.gb", romBytes(32768, 3));
  write("games/Zelda.gb", romBytes(65536, 9));
  registerContentDirectory();

  scan();
  ASSERT_EQ(entries().size(), 2u);
  const auto afterFirst = shape();
  const auto firstIds = entries().front().id;

  scan();
  scan();

  EXPECT_EQ(shape(), afterFirst);
  EXPECT_EQ(entries().front().id, firstIds) << "the entry was recreated rather than left alone";
}

TEST_F(LibraryEndToEndTest, MovingAFileKeepsTheEntryAndEverythingOnIt) {
  write("Chrono Trigger.sfc", romBytes(131072, 11));
  registerContentDirectory();
  scan();

  ASSERT_EQ(entries().size(), 1u);
  auto entry = entries().front();
  const auto originalId = entry.id;
  const auto originalHash = entry.contentHash;
  entry.displayName = "Chrono Trigger";
  entry.activeSaveSlot = 3;
  ASSERT_TRUE(m_library->update(entry));

  const auto bytes = romBytes(131072, 11);
  remove("Chrono Trigger.sfc");
  write("rpgs/moved/Chrono Trigger.sfc", bytes);
  scan();

  const auto moved = m_library->getEntryWithContentHash(originalHash);
  ASSERT_TRUE(moved.has_value());
  EXPECT_EQ(moved->id, originalId);
  EXPECT_EQ(moved->displayName, "Chrono Trigger");
  EXPECT_EQ(moved->activeSaveSlot, 3u);
  EXPECT_FALSE(moved->hidden) << "the game is on disk, so it must not be hidden";
  EXPECT_EQ(entries().size(), 1u) << "the move created a second entry";
}

TEST_F(LibraryEndToEndTest, AMissingFileKeepsItsEntryAndReaddingRestoresIt) {
  write("Metroid.nes", romBytes(40960, 5));
  registerContentDirectory();
  scan();

  ASSERT_EQ(entries().size(), 1u);
  const auto originalId = entries().front().id;

  remove("Metroid.nes");
  scan();

  ASSERT_EQ(entries().size(), 1u) << "the entry was deleted rather than kept";
  EXPECT_TRUE(entries().front().hidden);

  write("Metroid.nes", romBytes(40960, 5));
  scan();

  ASSERT_EQ(entries().size(), 1u);
  EXPECT_FALSE(entries().front().hidden);
  EXPECT_EQ(entries().front().id, originalId);
}

TEST_F(LibraryEndToEndTest, TheSameRomInTwoFoldersIsOneEntryWithTwoWaysIn) {
  const auto bytes = romBytes(65536, 21);
  write("us/Kirby.gb", bytes);
  write("backup/Kirby.gb", bytes);
  registerContentDirectory();

  scan();

  ASSERT_EQ(entries().size(), 1u);
  EXPECT_EQ(m_library->getRomFiles().size(), 2u);
  EXPECT_EQ(m_library->getRunConfigurations(entries().front().contentHash).size(), 2u);
}

TEST_F(LibraryEndToEndTest, TheSameBytesUnderDifferentNamesAreOneGame) {
  const auto bytes = romBytes(65536, 33);
  write("Super Mario Land.gb", bytes);
  write("smb (headered dump).gb", bytes);
  registerContentDirectory();

  scan();

  ASSERT_EQ(entries().size(), 1u);
  EXPECT_EQ(m_library->getRomFiles().size(), 2u);
}

TEST_F(LibraryEndToEndTest, AnArchiveEntryUnderADottedDirectoryIsReadCorrectly) {
  writeArchive("games.zip", "v1.0/Sonic.md", genesisCartridgeBytes("SEGA MEGA DRIVE ", 5));
  registerContentDirectory();

  scan();

  const auto files = m_library->getRomFiles();
  ASSERT_EQ(files.size(), 1u) << shape();
  EXPECT_EQ(files.front().m_platformId, platforms::PLATFORM_ID_SEGA_GENESIS);
}

TEST_F(LibraryEndToEndTest, TheCartridgeHashIsTheOneTheLoaderWillCompute) {
  write("Sonic.md", genesisCartridgeBytes("SEGA MEGA DRIVE ", 4));
  registerContentDirectory();
  scan();

  const auto files = m_library->getRomFiles();
  ASSERT_EQ(files.size(), 1u);

  RomFile loaded(QString::fromStdString(files.front().m_filePath));

  EXPECT_TRUE(loaded.isValid());
  EXPECT_EQ(loaded.getContentHash().toStdString(), files.front().m_contentHash)
      << "the launch hash and the catalogued hash disagree";
}

} // namespace firelight::library

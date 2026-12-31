#include <firelight/activity/sqlite_activity_log.hpp>
#include <firelight/saves/save_paths.hpp>

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QProcess>
#include <QTemporaryDir>
#include <SQLiteCpp/SQLiteCpp.h>
#include <algorithm>
#include <archive.h>
#include <archive_entry.h>
#include <gmock/gmock.h>
#include <gtest/gtest.h>
#include <initializer_list>

namespace firelight {

namespace {
constexpr int TIMEOUT_MS = 30000;

// A Game Boy program that counts its launches in the first byte of battery-backed save RAM
QByteArray launchCounterRom(const char variant = 'A') {
  QByteArray rom(32 * 1024, '\0');
  const auto put = [&rom](const int address, const std::initializer_list<unsigned char> bytes) {
    std::ranges::copy(bytes, rom.begin() + address);
  };

  put(0x100, {0x00, 0xC3, 0x50, 0x01}); // nop; jp 0x150
  put(0x134, {'C', 'O', 'U', 'N', 'T', static_cast<unsigned char>(variant)});
  put(0x147, {0x03, 0x00, 0x02}); // MBC1 with battery, 32 KB ROM, 8 KB RAM
  put(0x150, {
                 0x3E, 0x0A, 0xEA, 0x00, 0x00, // enable save RAM
                 0xFA, 0x01, 0xA0, 0xFE, 0x42, // has 0xA001 been marked by an earlier launch?
                 0x28, 0x09,                   // if so, skip the setup
                 0xAF, 0xEA, 0x00, 0xA0,       // count = 0
                 0x3E, 0x42, 0xEA, 0x01, 0xA0, // mark 0xA001
                 0x21, 0x00, 0xA0, 0x34,       // count += 1
                 0x18, 0xFE,                   // loop forever
             });

  unsigned char checksum = 0;
  for (int address = 0x134; address <= 0x14C; ++address) {
    checksum = checksum - static_cast<unsigned char>(rom[address]) - 1;
  }
  put(0x14D, {checksum});

  return rom;
}

std::string hashOf(const QByteArray &bytes) {
  return QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex().toStdString();
}
} // namespace

class LaunchE2eTest : public testing::Test {
protected:
  struct Result {
    bool finished = false;
    int exitCode = -1;
    std::string output;
  };

  struct Entry {
    std::string contentHash;
    int activeSaveSlot = 0;
  };

  void SetUp() override {
    ASSERT_TRUE(m_config.isValid());
    ASSERT_TRUE(m_games.isValid());
    ASSERT_TRUE(m_elsewhere.isValid());
  }

  Result run(const QStringList &args) {
    QProcess app;
    app.setWorkingDirectory(m_elsewhere.path());
    app.setProcessChannelMode(QProcess::MergedChannels);
    app.start(firelightExe(), QStringList{"--config-dir", m_config.path(), "--windowed"} + args);

    Result result;
    result.finished = app.waitForFinished(TIMEOUT_MS);
    if (!result.finished) {
      app.kill();
      app.waitForFinished();
    } else if (app.exitStatus() == QProcess::NormalExit) {
      result.exitCode = app.exitCode();
    }

    result.output = app.readAll().toStdString();
    return result;
  }

  void launch(const QString &game, const QStringList &extraArgs = {}) {
    const auto result = run(QStringList{"verify-launch", game, "--exit-on-close"} + extraArgs);
    ASSERT_TRUE(result.finished) << result.output;
    ASSERT_EQ(result.exitCode, 0) << result.output;
  }

  static void write(const QString &path, const QByteArray &bytes) {
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(bytes), bytes.size());
  }

  QString addGame(const QString &name, const QByteArray &bytes) {
    auto path = m_games.filePath(name);
    write(path, bytes);
    return path;
  }

  std::vector<activity::PlaySession> playSessions() {
    activity::SqliteActivityLog log(m_config.filePath("appdata/activity.db").toStdString());
    return log.getPlaySessions();
  }

  void addLibraryFolder(const QString &path) {
    SQLite::Database db(m_config.filePath("appdata/library.db").toStdString(), SQLite::OPEN_READWRITE);
    SQLite::Statement query(db, "INSERT INTO content_directoriesv1 (path, created_at) VALUES (?, 0);");
    query.bind(1, path.toStdString());
    query.exec();
  }

  std::vector<Entry> entries() {
    SQLite::Database db(m_config.filePath("appdata/library.db").toStdString());
    SQLite::Statement query(db, "SELECT content_hash, active_save_slot FROM entriesv1 WHERE hidden = 0;");

    std::vector<Entry> result;
    while (query.executeStep()) {
      result.push_back({.contentHash = query.getColumn(0).getString(), .activeSaveSlot = query.getColumn(1).getInt()});
    }

    return result;
  }

  int launchesCountedInSave(const std::string &contentHash, const int saveSlot) {
    const saves::SavePaths paths(m_config.filePath("saves").toStdString(), saves::DEFAULT_PROFILE_ID);
    QFile file(QString::fromStdString(paths.getSaveFile(contentHash, saveSlot).string()));
    if (!file.open(QIODevice::ReadOnly)) {
      return -1;
    }

    const auto bytes = file.readAll();
    return bytes.size() > 1 && bytes[1] == 0x42 ? static_cast<unsigned char>(bytes[0]) : -1;
  }

  QTemporaryDir m_config;
  QTemporaryDir m_games;
  QTemporaryDir m_elsewhere;

private:
  static QString firelightExe() { return qEnvironmentVariable("FIRELIGHT_EXE", FL_FIRELIGHT_EXE); }
};

TEST_F(LaunchE2eTest, PlayingAGameTracksItUnderTheChosenSlot) {
  const auto rom = launchCounterRom();
  ASSERT_NO_FATAL_FAILURE(launch(addGame("counter.gb", rom), {"--save-slot", "2"}));

  const auto library = entries();
  ASSERT_EQ(library.size(), 1u);
  EXPECT_EQ(library[0].contentHash, hashOf(rom));
  EXPECT_EQ(library[0].activeSaveSlot, 1);

  const auto sessions = playSessions();
  ASSERT_EQ(sessions.size(), 1u);
  EXPECT_EQ(sessions[0].contentHash, hashOf(rom));
  EXPECT_EQ(sessions[0].saveSlot, 2u);

  EXPECT_EQ(launchesCountedInSave(hashOf(rom), 2), 1);
  EXPECT_EQ(launchesCountedInSave(hashOf(rom), 1), -1);
}

TEST_F(LaunchE2eTest, ASecondLaunchLoadsTheSaveBack) {
  const auto rom = launchCounterRom();
  const auto game = addGame("counter.gb", rom);
  ASSERT_NO_FATAL_FAILURE(launch(game));
  ASSERT_NO_FATAL_FAILURE(launch(game));

  EXPECT_EQ(launchesCountedInSave(hashOf(rom), 1), 2);
  EXPECT_EQ(entries().size(), 1u);
  EXPECT_EQ(playSessions().size(), 2u);
}

TEST_F(LaunchE2eTest, ARelativePathWithAccentsLaunches) {
  const auto rom = launchCounterRom();
  const auto name = QString::fromUtf8("contad\u00f3r \u00f1.gb");
  ASSERT_NO_FATAL_FAILURE(write(m_elsewhere.filePath(name), rom));
  ASSERT_NO_FATAL_FAILURE(launch(name));

  EXPECT_EQ(launchesCountedInSave(hashOf(rom), 1), 1);
}

TEST_F(LaunchE2eTest, AGameInAZipLaunches) {
  const auto rom = launchCounterRom();
  const auto zip = m_games.filePath(QString::fromUtf8("contad\u00f3r.zip"));

  auto *writer = archive_write_new();
  archive_write_set_format_zip(writer);
  ASSERT_EQ(archive_write_open_filename_w(writer, zip.toStdWString().c_str()), ARCHIVE_OK);
  auto *entry = archive_entry_new();
  archive_entry_set_pathname(entry, "counter.gb");
  archive_entry_set_size(entry, rom.size());
  archive_entry_set_filetype(entry, AE_IFREG);
  archive_entry_set_perm(entry, 0644);
  archive_write_header(writer, entry);
  archive_write_data(writer, rom.constData(), rom.size());
  archive_entry_free(entry);
  archive_write_free(writer);

  ASSERT_NO_FATAL_FAILURE(launch(zip));

  EXPECT_EQ(launchesCountedInSave(hashOf(rom), 1), 1);
}

TEST_F(LaunchE2eTest, AFileWhoseContentsChangedLaunchesAsTheNewGame) {
  const auto before = launchCounterRom('A');
  const auto after = launchCounterRom('B');
  const auto game = addGame("counter.gb", before);
  ASSERT_NO_FATAL_FAILURE(launch(game));
  ASSERT_NO_FATAL_FAILURE(write(game, after));
  ASSERT_NO_FATAL_FAILURE(launch(game));

  EXPECT_EQ(launchesCountedInSave(hashOf(before), 1), 1);
  EXPECT_EQ(launchesCountedInSave(hashOf(after), 1), 1);
}

TEST_F(LaunchE2eTest, WithoutExitOnCloseTheVerifierStillQuits) {
  const auto result = run({"verify-launch", addGame("counter.gb", launchCounterRom())});

  ASSERT_TRUE(result.finished) << result.output;
  EXPECT_EQ(result.exitCode, 0) << result.output;
}

TEST_F(LaunchE2eTest, LaunchingAGameDoesNotScanTheLibrary) {
  const auto game = addGame("game.gb", launchCounterRom());
  launch(game);

  QTemporaryDir library;
  ASSERT_TRUE(library.isValid());
  write(library.filePath("other.gb"), launchCounterRom('B'));
  addLibraryFolder(library.path());
  launch(game);

  EXPECT_EQ(entries().size(), 1u);
}

TEST_F(LaunchE2eTest, AMissingFileFailsWithAReason) {
  const auto result = run({"verify-launch", "nope.gb", "--exit-on-close"});

  ASSERT_TRUE(result.finished) << result.output;
  EXPECT_EQ(result.exitCode, 7) << result.output;
  EXPECT_THAT(result.output, testing::HasSubstr("nope.gb"));
  EXPECT_TRUE(playSessions().empty());
}

TEST_F(LaunchE2eTest, ASaveSlotBelowOneIsAUsageError) {
  const auto result = run({"game.gb", "--save-slot", "0"});

  ASSERT_TRUE(result.finished) << result.output;
  EXPECT_NE(result.exitCode, 0);
  EXPECT_THAT(result.output, testing::HasSubstr("--save-slot"));
}

} // namespace firelight

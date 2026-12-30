#include <firelight/platforms/platform_id.hpp>

#include <QCryptographicHash>
#include <QFile>
#include <QTemporaryDir>
#include <archive.h>
#include <archive_entry.h>
#include <gtest/gtest.h>
#include <library/patch_file.hpp>
#include <library/rom_file.hpp>
#include <utility>

namespace firelight::library {
namespace {

QByteArray readFile(const QString &path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? file.readAll() : QByteArray();
}

void writeFile(const QString &path, const QByteArray &bytes) {
  QFile file(path);
  ASSERT_TRUE(file.open(QIODevice::WriteOnly));
  ASSERT_EQ(file.write(bytes), bytes.size());
}

QByteArray makeRom(const int size, const int seed) {
  QByteArray bytes(size, Qt::Uninitialized);

  for (int i = 0; i < size; ++i) {
    bytes[i] = static_cast<char>((i * 31 + seed) & 0xFF);
  }

  return bytes;
}

QString md5(const QByteArray &bytes) { return QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex(); }

RomFile romFrom(const QString &filename, const QByteArray &bytes) {
  // RomFile points at these bytes instead of copying them, so they have to outlive it
  return {filename, bytes.constData(), static_cast<size_t>(bytes.size())};
}

QByteArray toByteSwapped(const QByteArray &z64) {
  auto swapped = z64;

  for (qsizetype i = 0; i + 1 < swapped.size(); i += 2) {
    std::swap(swapped.data()[i], swapped.data()[i + 1]);
  }

  return swapped;
}

QByteArray toWordSwapped(const QByteArray &z64) {
  auto swapped = z64;

  for (qsizetype i = 0; i + 3 < swapped.size(); i += 4) {
    std::swap(swapped.data()[i], swapped.data()[i + 3]);
    std::swap(swapped.data()[i + 1], swapped.data()[i + 2]);
  }

  return swapped;
}

QByteArray megaDriveRom(const int size) {
  QByteArray rom(size, Qt::Uninitialized);

  for (int i = 0; i < size; ++i) {
    rom[i] = static_cast<char>((i * 7 + i / 251) & 0xFF);
  }

  const QByteArray magic("SEGA MEGA DRIVE ");
  rom.replace(0x100, magic.size(), magic);
  return rom;
}

} // namespace

TEST(RomFileTest, SuperGrafxAndPcEngineFilesHashTheSame) {
  const QTemporaryDir dir;
  ASSERT_TRUE(dir.isValid());

  const QByteArray bytes(8192, 'x');
  const auto sgxPath = dir.filePath("game.sgx");
  const auto pcePath = dir.filePath("game.pce");

  for (const auto &path : {sgxPath, pcePath}) {
    QFile file(path);
    ASSERT_TRUE(file.open(QIODevice::WriteOnly));
    ASSERT_EQ(file.write(bytes), bytes.size());
  }

  RomFile sgx(sgxPath);
  RomFile pce(pcePath);

  ASSERT_TRUE(sgx.isValid());
  ASSERT_TRUE(pce.isValid());
  EXPECT_EQ(sgx.getPlatformId(), platforms::PLATFORM_ID_SUPERGRAFX);
  EXPECT_EQ(pce.getPlatformId(), platforms::PLATFORM_ID_TURBOGRAFX16);

  const QString md5 = QCryptographicHash::hash(bytes, QCryptographicHash::Md5).toHex();
  EXPECT_EQ(sgx.getContentHash(), md5);
  EXPECT_EQ(pce.getContentHash(), md5);
}

TEST(RomFileTest, GbaRomHashesToItsKnownValue) {
  const auto bytes = readFile("test_resources/testrom.gba");
  ASSERT_FALSE(bytes.isEmpty()) << "test_resources/testrom.gba missing from the build directory";

  EXPECT_EQ(romFrom("testrom.gba", bytes).getContentHash(), "e26ee0d44e809351c8ce2d73c7400cdd");
}

TEST(RomFileTest, GbaContentBytesAreTheFileBytes) {
  const auto bytes = readFile("test_resources/testrom.gba");
  ASSERT_FALSE(bytes.isEmpty());

  EXPECT_EQ(romFrom("testrom.gba", bytes).getContentBytes(), bytes);
}

TEST(RomFileTest, DifferentBytesHashDifferently) {
  const QByteArray one("one");
  const QByteArray two("two");

  EXPECT_NE(romFrom("game.gba", one).getContentHash(), romFrom("game.gba", two).getContentHash());
}

TEST(RomFileTest, EveryN64DumpFormatOfOneRomHashesTheSame) {
  auto z64 = makeRom(4096, 5);
  z64.replace(0, 4, "\x80\x37\x12\x40");
  const auto v64 = toByteSwapped(z64);
  const auto n64 = toWordSwapped(z64);

  auto fromZ64 = romFrom("game.z64", z64);
  auto fromV64 = romFrom("game.v64", v64);
  auto fromN64 = romFrom("game.n64", n64);

  ASSERT_FALSE(fromZ64.getContentHash().isEmpty());
  EXPECT_EQ(fromV64.getContentHash(), fromZ64.getContentHash());
  EXPECT_EQ(fromN64.getContentHash(), fromZ64.getContentHash());

  EXPECT_EQ(fromV64.getContentBytes(), z64);
  EXPECT_EQ(fromN64.getContentBytes(), z64);
}

TEST(RomFileTest, TheINesHeaderDoesNotChangeTheHash) {
  const auto body = makeRom(4096, 7);
  QByteArray headered("NES\x1A\x02\x01", 6);
  headered.resize(16, 0);
  headered += body;

  auto withHeader = romFrom("game.nes", headered);
  auto withoutHeader = romFrom("game.nes", body);

  EXPECT_FALSE(withHeader.getContentHash().isEmpty());
  EXPECT_EQ(withHeader.getContentHash(), withoutHeader.getContentHash());

  // The core needs the header to pick a mapper
  EXPECT_EQ(withHeader.getContentBytes(), headered);
}

TEST(RomFileTest, TheSnesCopierHeaderDoesNotChangeTheHash) {
  const auto body = makeRom(2048, 1);
  const auto headered = QByteArray(512, static_cast<char>(0xAB)) + body;
  ASSERT_EQ(headered.size() % 1024, 512);

  auto withHeader = romFrom("game.sfc", headered);
  auto withoutHeader = romFrom("game.sfc", body);

  EXPECT_FALSE(withHeader.getContentHash().isEmpty());
  EXPECT_EQ(withHeader.getContentHash(), withoutHeader.getContentHash());
}

TEST(RomFileTest, APlainCartridgeIsLeftAlone) {
  for (const int size : {0x8000, 0x20000, 0x80000}) {
    const auto rom = megaDriveRom(size);
    auto hashed = romFrom("game.md", rom);

    EXPECT_EQ(hashed.getContentBytes(), rom) << "size " << size;
    EXPECT_EQ(hashed.getContentHash(), md5(rom)) << "size " << size;
  }
}

class RomFileLoadTest : public testing::Test {
protected:
  QTemporaryDir tempDir;

  void SetUp() override { ASSERT_TRUE(tempDir.isValid()); }

  QString writeZip(const QString &zipName, const std::string &entryName, const QByteArray &bytes) {
    const auto zipPath = tempDir.filePath(zipName);
    archive *a = archive_write_new();
    archive_write_set_format_zip(a);
    EXPECT_EQ(archive_write_open_filename(a, zipPath.toStdString().c_str()), ARCHIVE_OK);
    archive_entry *entry = archive_entry_new();
    archive_entry_set_pathname(entry, entryName.c_str());
    archive_entry_set_size(entry, bytes.size());
    archive_entry_set_filetype(entry, AE_IFREG);
    archive_entry_set_perm(entry, 0644);
    archive_write_header(a, entry);
    archive_write_data(a, bytes.constData(), bytes.size());
    archive_entry_free(entry);
    archive_write_close(a);
    archive_write_free(a);
    return zipPath;
  }
};

TEST_F(RomFileLoadTest, LoadsLooseCartridgeAndHashesIt) {
  const auto rom = makeRom(4096, 1);
  const auto path = tempDir.filePath("game.gb");
  writeFile(path, rom);

  RomFile loaded(path);

  ASSERT_TRUE(loaded.isValid());
  EXPECT_EQ(loaded.getContentBytes(), rom);
  EXPECT_EQ(loaded.getContentHash(), md5(rom));
}

TEST_F(RomFileLoadTest, InArchiveMatchesLooseFile) {
  const auto rom = makeRom(2048, 7);
  const auto loosePath = tempDir.filePath("loose.gb");
  writeFile(loosePath, rom);
  const auto zipPath = writeZip("game.zip", "inner.gb", rom);

  RomFile loose(loosePath);

  const auto zipBytes = readFile(zipPath);
  RomFile fromArchive("inner.gb", zipBytes.constData(), zipBytes.size(), zipPath);
  fromArchive.load();

  ASSERT_TRUE(loose.isValid());
  ASSERT_TRUE(fromArchive.isValid());
  EXPECT_EQ(fromArchive.getContentHash(), loose.getContentHash());
  EXPECT_EQ(fromArchive.getContentBytes(), loose.getContentBytes());
}

TEST_F(RomFileLoadTest, MissingFileIsInvalid) {
  RomFile loaded(tempDir.filePath("nope.gb"));

  EXPECT_FALSE(loaded.isValid());
  EXPECT_TRUE(loaded.getContentBytes().isEmpty());
  EXPECT_TRUE(loaded.getContentHash().isEmpty());
}

TEST_F(RomFileLoadTest, UnrecognizedFileTypeIsInvalid) {
  const auto bytes = makeRom(4096, 1);
  const auto path = tempDir.filePath("game.smd");
  writeFile(path, bytes);

  RomFile fromPath(path);
  auto fromData = romFrom(path, bytes);

  for (auto *rom : {&fromPath, &fromData}) {
    EXPECT_FALSE(rom->isValid());
    EXPECT_TRUE(rom->getContentHash().isEmpty());

    rom->load();

    EXPECT_FALSE(rom->isValid());
    EXPECT_TRUE(rom->getContentHash().isEmpty());
    EXPECT_TRUE(rom->getContentBytes().isEmpty());
  }
}

TEST_F(RomFileLoadTest, UnrecognizedFileTypeInArchiveIsInvalid) {
  const auto zipPath = writeZip("game.zip", "inner.smd", makeRom(4096, 1));
  const auto zipBytes = readFile(zipPath);
  RomFile rom("inner.smd", zipBytes.constData(), zipBytes.size(), zipPath);

  EXPECT_FALSE(rom.isValid());

  rom.load();

  EXPECT_FALSE(rom.isValid());
  EXPECT_TRUE(rom.getContentHash().isEmpty());
  EXPECT_TRUE(rom.getContentBytes().isEmpty());
}

TEST_F(RomFileLoadTest, ApplyPatchOnEmptyContentIsNoOp) {
  RomFile content(tempDir.filePath("nope.gb"));
  const PatchFile patch;

  content.applyPatchToContentBytes(patch);

  EXPECT_TRUE(content.getContentBytes().isEmpty());
  EXPECT_TRUE(content.getContentHash().isEmpty());
}

TEST_F(RomFileLoadTest, ApplyIpsPatchRewritesBytesAndHash) {
  const auto rom = makeRom(64, 9);
  const auto romPath = tempDir.filePath("base.gb");
  writeFile(romPath, rom);

  const QByteArray newBytes("\xAA\xBB\xCC", 3);
  const QByteArray offset("\x00\x00\x04", 3);
  const QByteArray size("\x00\x03", 2);
  const auto ipsPath = tempDir.filePath("patch.ips");
  writeFile(ipsPath, "PATCH" + offset + size + newBytes + "EOF");

  PatchFile patch;
  patch.m_filePath = ipsPath.toStdString();
  ASSERT_TRUE(patch.load());
  ASSERT_EQ(patch.getType(), PatchFile::IPS);

  RomFile content(romPath);
  ASSERT_TRUE(content.isValid());

  auto expected = rom;
  expected.replace(4, newBytes.size(), newBytes);

  content.applyPatchToContentBytes(patch);

  EXPECT_EQ(content.getContentBytes(), expected);
  EXPECT_EQ(content.getContentHash(), md5(expected));
  EXPECT_NE(content.getContentHash(), md5(rom));
}

} // namespace firelight::library

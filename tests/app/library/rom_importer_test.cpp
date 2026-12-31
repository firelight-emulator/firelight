#include <QFile>
#include <QTemporaryDir>
#include <gtest/gtest.h>
#include <library/rom_importer.hpp>
#include <library/sqlite_user_library.hpp>

namespace firelight::library {

class RomImporterTest : public testing::Test {
protected:
  QFileInfo write(const QString &name, const QByteArray &bytes) {
    const auto path = m_dir.filePath(name);
    QFile file(path);
    EXPECT_TRUE(file.open(QIODevice::WriteOnly));
    file.write(bytes);
    file.close();
    return QFileInfo(path);
  }

  QTemporaryDir m_dir;
  SqliteUserLibrary m_library{":memory:", ""};
  RomImporter m_importer{m_library};
};

TEST_F(RomImporterTest, RehashingAnUnchangedFileKeepsItsRow) {
  const auto file = write("game.gb", QByteArray(1024, 'a'));

  const auto first = m_importer.importRom(file, KnownFiles::Rehash);
  const auto second = m_importer.importRom(file, KnownFiles::Rehash);

  ASSERT_TRUE(first && second);
  EXPECT_EQ(first->m_id, second->m_id);
  EXPECT_EQ(m_library.getRomFiles().size(), 1u);
}

TEST_F(RomImporterTest, RehashingNoticesNewContentsOfTheSameSize) {
  const auto before = m_importer.importRom(write("game.gb", QByteArray(1024, 'a')), KnownFiles::Rehash);
  const auto after = m_importer.importRom(write("game.gb", QByteArray(1024, 'b')), KnownFiles::Rehash);

  ASSERT_TRUE(before && after);
  EXPECT_NE(before->m_contentHash, after->m_contentHash);
  EXPECT_EQ(m_library.getRomFiles().size(), 1u);
  EXPECT_TRUE(m_library.getRunConfigurations(QString::fromStdString(before->m_contentHash)).empty());
  EXPECT_EQ(m_library.getRunConfigurations(QString::fromStdString(after->m_contentHash)).size(), 1u);
}

TEST_F(RomImporterTest, SkippingKnownFilesStillReplacesAFileThatChangedSize) {
  m_importer.importRom(write("game.gb", QByteArray(1024, 'a')), KnownFiles::Skip);
  const auto after = m_importer.importRom(write("game.gb", QByteArray(2048, 'a')), KnownFiles::Skip);

  ASSERT_TRUE(after);
  const auto files = m_library.getRomFiles();
  ASSERT_EQ(files.size(), 1u);
  EXPECT_EQ(files[0].m_contentHash, after->m_contentHash);
}

} // namespace firelight::library

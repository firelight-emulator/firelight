#include "cli/data_dirs.hpp"

#include <QCoreApplication>
#include <QStandardPaths>
#include <gtest/gtest.h>

namespace firelight::cli {

TEST(DataDirsTest, ConfigDirHoldsEverything) {
  CliOptions opts;
  opts.configDir = "C:/tmp/fl";

  const auto dirs = resolveDataDirs(opts);

  EXPECT_EQ(dirs.docsPath, "C:/tmp/fl");
  EXPECT_EQ(dirs.appDataPath, "C:/tmp/fl/appdata");
  EXPECT_EQ(dirs.coreSystemPath, "C:/tmp/fl/appdata/core-system");
  EXPECT_EQ(dirs.romsPath, "C:/tmp/fl/roms");
  EXPECT_EQ(dirs.savesPath, "C:/tmp/fl/saves");
}

TEST(DataDirsTest, ConfigDirWinsOverPortable) {
  CliOptions opts;
  opts.configDir = "C:/tmp/fl";
  opts.portable = true;

  EXPECT_EQ(resolveDataDirs(opts).docsPath, "C:/tmp/fl");
}

TEST(DataDirsTest, PortableUsesTheExecutableFolder) {
  CliOptions opts;
  opts.portable = true;

  const auto dirs = resolveDataDirs(opts);
  const auto exeDir = QCoreApplication::applicationDirPath();

  EXPECT_EQ(dirs.docsPath, exeDir);
  EXPECT_EQ(dirs.appDataPath, exeDir + "/appdata");
  EXPECT_EQ(dirs.romsPath, exeDir + "/roms");
}

TEST(DataDirsTest, DefaultsToThePlatformFolders) {
  const auto dirs = resolveDataDirs(CliOptions{});

  EXPECT_EQ(dirs.docsPath, QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation) + "/Firelight");
  EXPECT_EQ(dirs.appDataPath, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
  EXPECT_EQ(dirs.savesPath, dirs.docsPath + "/saves");
}

} // namespace firelight::cli

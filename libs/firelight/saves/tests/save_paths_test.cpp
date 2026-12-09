#include <firelight/saves/save_paths.hpp>

#include <filesystem>
#include <gtest/gtest.h>

namespace firelight::saves {
namespace fs = std::filesystem;

// Paths for the default profile in a save directory at C:/saves
class SavePathsTest : public testing::Test {
protected:
  SavePaths m_paths{"C:/saves", DEFAULT_PROFILE_ID};
};

TEST_F(SavePathsTest, SaveDirectoryIsTheOneItWasGiven) { EXPECT_EQ(m_paths.getSaveDirectory(), fs::path("C:/saves")); }

TEST_F(SavePathsTest, ProfileIsTheFirstLevel) {
  EXPECT_EQ(m_paths.getProfileDirectory(), fs::path("C:/saves/default"));
}

TEST_F(SavePathsTest, GameIsUnderTheProfile) {
  EXPECT_EQ(m_paths.getGameDirectory("abc"), fs::path("C:/saves/default/abc"));
}

TEST_F(SavePathsTest, SaveFileIsUnderItsSlot) {
  EXPECT_EQ(m_paths.getSlotDirectory("abc", 3), fs::path("C:/saves/default/abc/slot3"));
  EXPECT_EQ(m_paths.getSaveFile("abc", 3), fs::path("C:/saves/default/abc/slot3/savefile.srm"));
}

TEST_F(SavePathsTest, SaveMetadataSitsNextToTheSaveFile) {
  EXPECT_EQ(m_paths.getSaveMetadataFile("abc", 3), fs::path("C:/saves/default/abc/slot3/save-meta.json"));
}

TEST_F(SavePathsTest, SuspendPointFolderIsNamedByItsSlot) {
  EXPECT_EQ(m_paths.getSuspendPointDirectory("abc", 2, 1), fs::path("C:/saves/default/abc/slot2/suspendpoints/slot1"));
}

TEST_F(SavePathsTest, SuspendPointFilesAreInItsFolder) {
  const fs::path folder("C:/saves/default/abc/slot2/suspendpoints/slot3");

  EXPECT_EQ(m_paths.getSuspendPointStateFile("abc", 2, 3), folder / "suspendpoint.state");
  EXPECT_EQ(m_paths.getScreenshotFile("abc", 2, 3), folder / "screenshot.png");
  EXPECT_EQ(m_paths.getRcheevosStateFile("abc", 2, 3), folder / "rcheevos.state");
  EXPECT_EQ(m_paths.getSuspendPointMetadataFile("abc", 2, 3), folder / "point-meta.json");
}

TEST_F(SavePathsTest, SharedCoreDirectoryIsOutsideTheProfile) {
  EXPECT_EQ(m_paths.getSharedCoreDirectory(), fs::path("C:/saves/shared"));
}

} // namespace firelight::saves

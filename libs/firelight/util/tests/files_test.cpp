#include <firelight/util/files.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <iterator>
#include <string>

namespace firelight::util {
namespace fs = std::filesystem;

// Gives each test its own empty folder inside the temp folder
class FilesTest : public testing::Test {
protected:
  // Creates the test's folder
  void SetUp() override {
    const auto unique = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    m_directory = fs::temp_directory_path() / ("fl_util_files_test_" + unique);
    fs::create_directories(m_directory);
  }

  // Removes the test's folder
  void TearDown() override {
    std::error_code ec;
    fs::remove_all(m_directory, ec);
  }

  // Reads a whole file into a string
  static std::string readFile(const fs::path &path) {
    std::ifstream in(path, std::ios::binary);
    return {std::istreambuf_iterator(in), std::istreambuf_iterator<char>()};
  }

  fs::path m_directory;
};

TEST_F(FilesTest, WritesANewFile) {
  const std::string data = "hello";
  ASSERT_TRUE(writeAtomic(m_directory / "file.bin", data.data(), data.size()));

  EXPECT_EQ(readFile(m_directory / "file.bin"), "hello");
}

TEST_F(FilesTest, ReplacesAnExistingFile) {
  const std::string first = "first contents";
  const std::string second = "second";
  ASSERT_TRUE(writeAtomic(m_directory / "file.bin", first.data(), first.size()));
  ASSERT_TRUE(writeAtomic(m_directory / "file.bin", second.data(), second.size()));

  EXPECT_EQ(readFile(m_directory / "file.bin"), "second");
}

TEST_F(FilesTest, FailsWhenTheFolderDoesNotExist) {
  const std::string data = "hello";

  EXPECT_FALSE(writeAtomic(m_directory / "missing" / "file.bin", data.data(), data.size()));
}

TEST_F(FilesTest, LeavesNoTempFileBehind) {
  const std::string data = "hello";
  ASSERT_TRUE(writeAtomic(m_directory / "file.bin", data.data(), data.size()));

  EXPECT_FALSE(fs::exists(m_directory / "file.bin.tmp"));
  EXPECT_EQ(std::distance(fs::directory_iterator(m_directory), fs::directory_iterator()), 1);
}

} // namespace firelight::util

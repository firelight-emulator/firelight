#include <firelight/saves/metadata_files.hpp>

#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <nlohmann/json.hpp>
#include <string>

namespace firelight::saves {
namespace fs = std::filesystem;

// Gives each test its own empty folder inside the temp folder
class MetadataFilesTest : public testing::Test {
protected:
  // Creates the test's folder
  void SetUp() override {
    const auto unique = std::to_string(std::chrono::steady_clock::now().time_since_epoch().count());
    m_directory = fs::temp_directory_path() / ("fl_metadata_files_test_" + unique);
    fs::create_directories(m_directory);
  }

  // Removes the test's folder
  void TearDown() override {
    std::error_code ec;
    fs::remove_all(m_directory, ec);
  }

  // Writes text to a file in the test's folder and returns its path
  [[nodiscard]] fs::path writeText(const std::string &text) const {
    const auto file = m_directory / "meta.json";
    std::ofstream(file, std::ios::binary) << text;
    return file;
  }

  fs::path m_directory;
};

TEST_F(MetadataFilesTest, SaveMetadataRoundTrips) {
  const SaveMetadata written{
      .uuid = "6f1c2c1e-6c9b-4c38-9d2e-0b7f7a3d5e21", .md5 = "abc", .createdAt = 1, .modifiedAt = 2};
  ASSERT_TRUE(writeSaveMetadata(m_directory / "save-meta.json", written));

  EXPECT_EQ(readSaveMetadata(m_directory / "save-meta.json"), written);
}

TEST_F(MetadataFilesTest, PointMetadataRoundTrips) {
  const PointMetadata written{
      .uuid = "0d7e5c4b-1f0a-4e2b-8c55-3a9d2b7f6e10", .md5 = "def", .locked = true, .createdAt = 3, .modifiedAt = 4};
  ASSERT_TRUE(writePointMetadata(m_directory / "point-meta.json", written));

  EXPECT_EQ(readPointMetadata(m_directory / "point-meta.json"), written);
}

TEST_F(MetadataFilesTest, WrittenFilesCarryTheVersion) {
  ASSERT_TRUE(writeSaveMetadata(m_directory / "save-meta.json", SaveMetadata{}));
  ASSERT_TRUE(writePointMetadata(m_directory / "point-meta.json", PointMetadata{}));

  const auto saveJson = nlohmann::json::parse(std::ifstream(m_directory / "save-meta.json"));
  const auto pointJson = nlohmann::json::parse(std::ifstream(m_directory / "point-meta.json"));
  EXPECT_EQ(saveJson.at("version"), 1);
  EXPECT_EQ(pointJson.at("version"), 1);
}

TEST_F(MetadataFilesTest, MissingFileReadsAsNothing) {
  EXPECT_FALSE(readSaveMetadata(m_directory / "missing.json").has_value());
  EXPECT_FALSE(readPointMetadata(m_directory / "missing.json").has_value());
}

TEST_F(MetadataFilesTest, MalformedFileReadsAsNothing) {
  const auto file = writeText("{not json");

  EXPECT_FALSE(readSaveMetadata(file).has_value());
  EXPECT_FALSE(readPointMetadata(file).has_value());
}

TEST_F(MetadataFilesTest, NonObjectReadsAsNothing) {
  const auto file = writeText("[1, 2]");

  EXPECT_FALSE(readSaveMetadata(file).has_value());
  EXPECT_FALSE(readPointMetadata(file).has_value());
}

TEST_F(MetadataFilesTest, WrongTypeReadsAsNothing) {
  const auto file = writeText(R"({"version": 1, "md5": 5})");

  EXPECT_FALSE(readSaveMetadata(file).has_value());
  EXPECT_FALSE(readPointMetadata(file).has_value());
}

TEST_F(MetadataFilesTest, MissingFieldTakesItsDefault) {
  const auto file = writeText(R"({"version": 1, "md5": "abc"})");

  const auto metadata = readPointMetadata(file);
  ASSERT_TRUE(metadata.has_value());
  EXPECT_EQ(metadata->md5, "abc");
  EXPECT_EQ(metadata->uuid, "");
  EXPECT_FALSE(metadata->locked);
  EXPECT_EQ(metadata->createdAt, 0);
  EXPECT_EQ(metadata->modifiedAt, 0);
}

} // namespace firelight::saves

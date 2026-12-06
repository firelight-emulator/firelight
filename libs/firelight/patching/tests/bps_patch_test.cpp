// TODO: NEEDS REVIEW
#include <firelight/patching/bps_patch.hpp>

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <tuple>
#include <vector>
#include <zlib.h>

constexpr auto PATCH_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.bps";
constexpr auto ROM_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.z64";

// @brief Test fixture for BPS (Binary Patch System) patch functionality
//
// Tests the BPS patch format implementation, including patch parsing, metadata
// extraction, CRC32 validation, and ROM patching operations. BPS is a more
// advanced binary patch format with built-in error detection and metadata support
class BPSPatchTest : public testing::Test {};

// TODO
// @brief Test BPS patch constructor and metadata parsing
//
// Verifies that a BPS patch file is correctly parsed, extracting input/output
// file sizes, metadata, patch actions, and CRC32 checksums. Tests against a
// well-formatted BPS file with 16 patch actions covering every action type
TEST_F(BPSPatchTest, ConstructorTest) {
  // TODO
  // Each one is type, length, relative offset
  const std::vector<std::tuple<int64_t, int64_t, int64_t>> expectedActions = {
      {0, 32, 0},           {1, 20, 0},        {0, 65484, 0},         {1, 1, 0},
      {3, 4095, 65536},     {0, 978944, 0},    {2, 32768, 2097152},   {0, 2064384, 0},
      {2, 16384, -1867776}, {3, 4096, 978945}, {0, 8400896, 0},       {2, 65536, -274432},
      {3, 20, -1052640},    {1, 1, 0},         {3, 950235, 11632608}, {1, 16, 0}};

  const firelight::patching::BPSPatch patch(PATCH_PATH);
  ASSERT_TRUE(patch.isValid());

  ASSERT_EQ(patch.getInputFileSize(), 11567104);
  ASSERT_EQ(patch.getOutputFileSize(), 12582912);
  ASSERT_EQ(patch.getMetadata(), "Firelight patching test");
  ASSERT_EQ(patch.getInputFileCRC32Checksum(), 0xCD3FE53B);
  ASSERT_EQ(patch.getOutputFileCRC32Checksum(), 0x74F75271);
  ASSERT_EQ(patch.getPatchFileCRC32Checksum(), 0xCFDD4F83);

  const auto actions = patch.getActions();
  ASSERT_EQ(actions.size(), expectedActions.size());

  for (size_t i = 0; i < expectedActions.size(); ++i) {
    ASSERT_EQ(actions[i].type, std::get<0>(expectedActions[i]));
    ASSERT_EQ(actions[i].length, std::get<1>(expectedActions[i]));
    ASSERT_EQ(actions[i].relativeOffset, std::get<2>(expectedActions[i]));
  }
}

// @brief Test BPS patch application and CRC32 validation
//
// Verifies that a BPS patch can be successfully applied to ROM data and that
// the resulting patched data matches the expected CRC32 checksum. Tests both
// the patching functionality and integrity validation using a test ROM file
TEST_F(BPSPatchTest, PatchRomTest) {
  const firelight::patching::BPSPatch patch(PATCH_PATH);

  const auto romSize = std::filesystem::file_size(ROM_PATH);

  std::ifstream romFile(ROM_PATH, std::ios::binary);
  std::vector<uint8_t> romData(romSize);
  romFile.read(reinterpret_cast<char *>(romData.data()), romSize);

  romFile.close();

  const auto patchedData = patch.patchRom(romData);
  uint32_t crc = crc32(0L, nullptr, 0);
  crc = crc32(crc, patchedData.data(), patchedData.size());

  ASSERT_EQ(crc, patch.getOutputFileCRC32Checksum());
}

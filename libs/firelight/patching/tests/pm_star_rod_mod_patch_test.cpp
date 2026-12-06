// TODO: NEEDS REVIEW
#include "gtest/gtest.h"

#include <firelight/patching/pm_star_rod_mod_patch.hpp>
#include <firelight/patching/yay_0_codec.hpp>

#include <filesystem>
#include <fstream>
#include <zlib.h>

constexpr auto PATCH_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.mod";
constexpr auto ROM_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.z64";

// @brief Test fixture for Paper Mario Star Rod mod patch functionality
//
// Tests the PM Star Rod mod patch format implementation, including parsing
// of compressed .mod files, Yay0 decompression, patch record extraction,
// and ROM patching operations specific to Paper Mario ROM hacks
class PMStarRodModPatchTest : public testing::Test {
protected:
  void SetUp() override {}

  void TearDown() override {}
};

// TODO
// @brief Test PM Star Rod mod patch constructor and record parsing
//
// Verifies that a compressed .mod file can be loaded, decompressed using Yay0,
// and parsed to extract patch records. Tests against a well-formatted mod file
// with an expected 5 patch records
TEST_F(PMStarRodModPatchTest, ConstructorTest) {
  const auto size = std::filesystem::file_size(PATCH_PATH);

  std::ifstream file(PATCH_PATH, std::ios::binary);

  std::vector<uint8_t> data(size);
  file.read(reinterpret_cast<char *>(data.data()), size);

  file.close();

  const auto decompressed = firelight::patching::Yay0Codec::decompress(data.data());

  auto patch = firelight::patching::PMStarRodModPatch(decompressed);
  ASSERT_EQ(patch.getRecords().size(), 5);
}

// TODO
// @brief Test PM Star Rod mod patch application to an N64 ROM
//
// Verifies that a PM Star Rod mod patch can be successfully applied to an
// N64 ROM file, producing the expected output size and CRC32 checksum. Tests the
// complete workflow of loading, decompressing, and applying a mod patch
TEST_F(PMStarRodModPatchTest, PatchRomTest) {
  const auto size = std::filesystem::file_size(PATCH_PATH);

  std::ifstream file(PATCH_PATH, std::ios::binary);

  std::vector<uint8_t> data(size);
  file.read(reinterpret_cast<char *>(data.data()), size);

  file.close();

  const auto decompressed = firelight::patching::Yay0Codec::decompress(data.data());

  auto patch = firelight::patching::PMStarRodModPatch(decompressed);

  const auto romSize = std::filesystem::file_size(ROM_PATH);

  std::ifstream romFile(ROM_PATH, std::ios::binary);

  std::vector<uint8_t> romData(romSize);
  romFile.read(reinterpret_cast<char *>(romData.data()), romSize);

  romFile.close();

  auto result = patch.patchRom(romData);
  ASSERT_EQ(result.size(), 12582912);

  uint32_t crc = crc32(0L, nullptr, 0);
  crc = crc32(crc, result.data(), result.size());
  ASSERT_EQ(crc, 0x74F75271);
}

// TODO
// @brief Test that the output size comes from whichever mod record reaches furthest, not the last one
TEST_F(PMStarRodModPatchTest, EarlierRecordReachingFurtherSetsTheSize) {
  const std::vector<uint8_t> input(4);

  // TODO
  // A 6-byte record at offset 2, then a 1-byte record at offset 0
  const std::vector<uint8_t> patchData = {'P', 'M', 'S', 'R', 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 6,
                                          1,   2,   3,   4,   5, 6, 0, 0, 0, 0, 0, 0, 0, 1, 9};
  const firelight::patching::PMStarRodModPatch patch(patchData);

  const std::vector<uint8_t> expected = {9, 0, 1, 2, 3, 4, 5, 6};
  ASSERT_EQ(patch.patchRom(input), expected);
}

// TODO
// @brief Test that a mod patch with no records returns the input unchanged
TEST_F(PMStarRodModPatchTest, EmptyPatchReturnsTheInput) {
  const std::vector<uint8_t> input = {1, 2, 3, 4};
  const std::vector<uint8_t> patchData = {'P', 'M', 'S', 'R', 0, 0, 0, 0};
  const firelight::patching::PMStarRodModPatch patch(patchData);

  ASSERT_EQ(patch.patchRom(input), input);
}

#include "gtest/gtest.h"

#include <firelight/patching/pm_star_rod_mod_patch.hpp>
#include <firelight/patching/yay_0_codec.hpp>

#include <filesystem>
#include <fstream>
#include <zlib.h>

constexpr auto PATCH_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.mod";
constexpr auto ROM_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/240pSuite.z64";

class PMStarRodModPatchTest : public testing::Test {
protected:
  void SetUp() override {}

  void TearDown() override {}
};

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

// @brief Test that the output size comes from whichever mod record reaches furthest, not the last one
TEST_F(PMStarRodModPatchTest, EarlierRecordReachingFurtherSetsTheSize) {
  const std::vector<uint8_t> input(4);

  // A 6-byte record at offset 2, then a 1-byte record at offset 0
  const std::vector<uint8_t> patchData = {'P', 'M', 'S', 'R', 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 6,
                                          1,   2,   3,   4,   5, 6, 0, 0, 0, 0, 0, 0, 0, 1, 9};
  const firelight::patching::PMStarRodModPatch patch(patchData);

  const std::vector<uint8_t> expected = {9, 0, 1, 2, 3, 4, 5, 6};
  ASSERT_EQ(patch.patchRom(input), expected);
}

TEST_F(PMStarRodModPatchTest, EmptyPatchReturnsTheInput) {
  const std::vector<uint8_t> input = {1, 2, 3, 4};
  const std::vector<uint8_t> patchData = {'P', 'M', 'S', 'R', 0, 0, 0, 0};
  const firelight::patching::PMStarRodModPatch patch(patchData);

  ASSERT_EQ(patch.patchRom(input), input);
}

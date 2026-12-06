// TODO: NEEDS REVIEW
#include <firelight/patching/ips_patch.hpp>

#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <spdlog/spdlog.h>
#include <zlib.h>

constexpr auto PATCH_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/goodboy-demo-en.ips";
constexpr auto ROM_PATH = FL_PATCHING_TEST_RESOURCES_DIR "/goodboy-demo-en.gba";

// @brief Test fixture for IPS (International Patching System) patch functionality
//
// Tests the IPS patch format implementation, including patch parsing, validation,
// and ROM patching operations. IPS is a binary patch format commonly used for
// ROM hacking and game modifications
class IPSPatchTest : public testing::Test {};

// TODO
// @brief Test IPS patch constructor and record parsing
//
// Verifies that an IPS patch file is correctly parsed, with all patch records
// extracted with proper offset, data size, and repeat count values. Tests against
// a well-formatted IPS file with 12 expected patch records
TEST_F(IPSPatchTest, ConstructorTest) {
  // Each one is offset, size, repeat
  const std::vector<std::tuple<uint32_t, uint32_t, uint32_t>> expectedValues = {
      {160, 9, 1},       {189, 1, 1},         {4194304, 1, 8192},  {8388608, 26625, 1},
      {8415233, 1, 16},  {8415249, 65535, 1}, {8480784, 36889, 1}, {8517673, 1, 24},
      {8517697, 528, 1}, {8518225, 1, 18},    {8518243, 1437, 1},  {13220420, 39, 1}};

  const firelight::patching::IPSPatch patch(PATCH_PATH);
  ASSERT_TRUE(patch.isValid());

  constexpr int expectedNumRecords = 12;
  ASSERT_EQ(patch.getRecords().size(), expectedNumRecords);

  for (int i = 0; i < expectedNumRecords; ++i) {
    ASSERT_EQ(patch.getRecords()[i].offset, std::get<0>(expectedValues[i]));
    ASSERT_EQ(patch.getRecords()[i].data.size(), std::get<1>(expectedValues[i]));
    ASSERT_EQ(patch.getRecords()[i].numTimesToWrite, std::get<2>(expectedValues[i]));
  }
}

// TODO
// @brief Test IPS patch application to ROM data
//
// Verifies that an IPS patch can be successfully applied to ROM data and that
// the resulting patched data matches the expected size and CRC32 checksum. Tests
// the core patching functionality using a GBA ROM file
TEST_F(IPSPatchTest, PatchRomTest) {
  const firelight::patching::IPSPatch patch(PATCH_PATH);
  ASSERT_TRUE(patch.isValid());

  const auto romSize = std::filesystem::file_size(ROM_PATH);

  std::ifstream romFile(ROM_PATH, std::ios::binary);
  std::vector<uint8_t> romData(romSize);
  romFile.read(reinterpret_cast<char *>(romData.data()), romSize);

  romFile.close();

  const auto patchedData = patch.patchRom(romData);
  ASSERT_EQ(patchedData.size(), 13220676);

  uint32_t crc = crc32(0L, nullptr, 0);
  crc = crc32(crc, patchedData.data(), patchedData.size());
  ASSERT_EQ(crc, 0xD1177639);
}

// TODO
// @brief Test that the output size comes from whichever IPS record reaches furthest, not the last one
TEST_F(IPSPatchTest, EarlierRecordReachingFurtherSetsTheSize) {
  const std::vector<uint8_t> input(4);

  // TODO
  // A 6-byte record at offset 2, then a 1-byte record at offset 0
  const std::vector<uint8_t> patchData = {'P', 'A', 'T', 'C',  'H',  0x00, 0x00, 0x02, 0x00, 0x06, 1,   2,  3,
                                          4,   5,   6,   0x00, 0x00, 0x00, 0x00, 0x01, 9,    'E',  'O', 'F'};
  const firelight::patching::IPSPatch patch(patchData);

  const std::vector<uint8_t> expected = {9, 0, 1, 2, 3, 4, 5, 6};
  ASSERT_EQ(patch.patchRom(input), expected);
}

// TODO
// @brief Test that an IPS patch with no records returns the input unchanged
TEST_F(IPSPatchTest, EmptyPatchReturnsTheInput) {
  const std::vector<uint8_t> input = {1, 2, 3, 4};
  const std::vector<uint8_t> patchData = {'P', 'A', 'T', 'C', 'H', 'E', 'O', 'F'};
  const firelight::patching::IPSPatch patch(patchData);

  ASSERT_EQ(patch.patchRom(input), input);
}

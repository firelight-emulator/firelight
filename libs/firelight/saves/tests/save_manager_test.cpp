#include <firelight/saves/save_manager_impl.hpp>

#include <atomic>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <gtest/gtest.h>
#include <memory>
#include <nlohmann/json.hpp>
#include <regex>
#include <string>
#include <vector>

namespace firelight::saves {
namespace fs = std::filesystem;

namespace {
std::atomic_int g_counter{0};

// A content hash shaped like main's, for saves in the old layout
constexpr auto OLD_HASH = "0123456789abcdef0123456789abcdef";

// The bytes of a string as save RAM
std::vector<char> bytesOf(const std::string &s) { return {s.begin(), s.end()}; }

// The bytes of a string as suspend point data
std::vector<uint8_t> uBytesOf(const std::string &s) { return {s.begin(), s.end()}; }

// A suspend point holding only the given state
SuspendPoint makeSuspendPoint(const std::string &contentHash, const int saveSlot, const std::string &state) {
  SuspendPoint point;
  point.contentHash = contentHash;
  point.saveSlot = saveSlot;
  point.state = uBytesOf(state);
  point.timestamp = 0;
  return point;
}

// Reads a JSON file
nlohmann::json readJson(const fs::path &file) { return nlohmann::json::parse(std::ifstream(file)); }

// Replaces a file's contents with a JSON value
void writeJson(const fs::path &file, const nlohmann::json &json) {
  std::ofstream(file, std::ios::binary) << json.dump();
}

// Writes text to a file, creating its folder first
void writeText(const fs::path &file, const std::string &text) {
  fs::create_directories(file.parent_path());
  std::ofstream(file, std::ios::binary) << text;
}

// Whether text is a lowercase version 4 uuid
bool isUuid(const std::string &text) {
  static const std::regex UUID_PATTERN("^[0-9a-f]{8}-[0-9a-f]{4}-4[0-9a-f]{3}-[89ab][0-9a-f]{3}-[0-9a-f]{12}$");
  return std::regex_match(text, UUID_PATTERN);
}
} // namespace

// A save manager over its own empty folder inside the temp folder
class SaveManagerTest : public testing::Test {
protected:

  // Creates the folder and the save manager
  void SetUp() override {
    const auto unique =
        std::to_string(std::chrono::steady_clock::now().time_since_epoch().count()) + "_" + std::to_string(g_counter++);
    m_tempDir = fs::temp_directory_path() / ("fl_saves_test_" + unique);
    create_directories(m_tempDir);
    m_saveManager = std::make_unique<SaveManager>(m_tempDir.string());
  }

  // Removes the folder
  void TearDown() override {
    std::error_code ec;
    remove_all(m_tempDir, ec);
  }

  // Replaces the save manager with a new one over the same folder
  void reopen() { m_saveManager = std::make_unique<SaveManager>(m_tempDir.string()); }

  // The folder of one of m_hash's save slots in the default profile
  [[nodiscard]] fs::path slotDir(const int saveSlot) const {
    return m_tempDir / "default" / m_hash / ("slot" + std::to_string(saveSlot));
  }

  // The folder of one of m_hash's suspend points in the default profile
  [[nodiscard]] fs::path pointDir(const int saveSlot, const int suspendPointSlot) const {
    return slotDir(saveSlot) / "suspendpoints" / ("slot" + std::to_string(suspendPointSlot));
  }

  fs::path m_tempDir;
  std::unique_ptr<SaveManager> m_saveManager;
  const std::string m_hash = "abc123hash";
};

TEST_F(SaveManagerTest, EmptySlotsReportNoData) {
  const auto list = m_saveManager->getSaveFileInfoList(m_hash);
  ASSERT_EQ(list.size(), 8u);

  for (const auto &info : list) {
    EXPECT_FALSE(info.hasData);
  }
}

TEST_F(SaveManagerTest, WriteThenReadRoundTrips) {
  const auto data = bytesOf("hello-save-data");
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());

  const auto readBack = m_saveManager->readSaveData(m_hash, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), data);
}

TEST_F(SaveManagerTest, WriteCreatesFileAtSlotPath) {
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 3, Savefile(bytesOf("x"))).get());

  EXPECT_TRUE(fs::exists(m_tempDir / "default" / m_hash / "slot3" / "savefile.srm"));
}

TEST_F(SaveManagerTest, FirstWriteRecordsMetadata) {
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(bytesOf("data"))).get());

  const auto json = readJson(slotDir(1) / "save-meta.json");
  EXPECT_EQ(json.at("version"), 1);
  EXPECT_TRUE(isUuid(json.at("uuid").get<std::string>())) << json.at("uuid");
  EXPECT_EQ(json.at("md5"), "8d777f385d3dfec8815d20f7496026dc");
  EXPECT_GT(json.at("createdAt").get<int64_t>(), 0);
  EXPECT_GT(json.at("modifiedAt").get<int64_t>(), 0);
}

TEST_F(SaveManagerTest, RewriteKeepsCreatedAtAndUuid) {
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(bytesOf("aaaa"))).get());
  auto json = readJson(slotDir(1) / "save-meta.json");
  const auto uuid = json.at("uuid").get<std::string>();
  json["createdAt"] = 1;
  json["modifiedAt"] = 1;
  writeJson(slotDir(1) / "save-meta.json", json);

  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(bytesOf("bbbb"))).get());

  const auto rewritten = readJson(slotDir(1) / "save-meta.json");
  EXPECT_EQ(rewritten.at("createdAt"), 1);
  EXPECT_GT(rewritten.at("modifiedAt").get<int64_t>(), 1);
  EXPECT_EQ(rewritten.at("uuid"), uuid);
}

TEST_F(SaveManagerTest, TwoSlotsGetDifferentUuids) {
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(bytesOf("one"))).get());
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 2, Savefile(bytesOf("two"))).get());

  EXPECT_NE(readJson(slotDir(1) / "save-meta.json").at("uuid"), readJson(slotDir(2) / "save-meta.json").at("uuid"));
}

TEST_F(SaveManagerTest, UnchangedDataSkipsRewrite) {
  const auto data = bytesOf("same-bytes");
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());
  auto json = readJson(slotDir(1) / "save-meta.json");
  json["modifiedAt"] = 1;
  writeJson(slotDir(1) / "save-meta.json", json);

  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());

  EXPECT_EQ(readJson(slotDir(1) / "save-meta.json").at("modifiedAt"), 1);
}

TEST_F(SaveManagerTest, MissingSaveFileIsRewrittenEvenWhenMetadataMatches) {
  const auto data = bytesOf("same-bytes");
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());
  fs::remove(slotDir(1) / "savefile.srm");

  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());

  EXPECT_TRUE(fs::exists(slotDir(1) / "savefile.srm"));
}

TEST_F(SaveManagerTest, HandReplacedSaveIsRewrittenEvenWhenMetadataMatches) {
  const auto data = bytesOf("from-the-game");
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());
  writeText(slotDir(1) / "savefile.srm", "copied-in-by-hand");

  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());

  const auto readBack = m_saveManager->readSaveData(m_hash, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), data);
}

TEST_F(SaveManagerTest, SaveWithoutMetadataGetsItWithoutRewriting) {
  const auto saveFile = slotDir(2) / "savefile.srm";
  writeText(saveFile, "copied");
  const auto yesterday = fs::last_write_time(saveFile) - std::chrono::hours(24);
  fs::last_write_time(saveFile, yesterday);

  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 2, Savefile(bytesOf("copied"))).get());

  EXPECT_EQ(fs::last_write_time(saveFile), yesterday);
  const auto json = readJson(slotDir(2) / "save-meta.json");
  const auto anHourAgo = std::chrono::duration_cast<std::chrono::milliseconds>(
                             (std::chrono::system_clock::now() - std::chrono::hours(1)).time_since_epoch())
                             .count();
  EXPECT_TRUE(isUuid(json.at("uuid").get<std::string>())) << json.at("uuid");
  EXPECT_EQ(json.at("md5"), "ac9f7584d3fd6d49faa7bcf5e1ebec1f");
  EXPECT_LT(json.at("modifiedAt").get<int64_t>(), anHourAgo);
  EXPECT_EQ(json.at("createdAt"), json.at("modifiedAt"));
}

TEST_F(SaveManagerTest, ListingReadsTimesFromMetadata) {
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(bytesOf("data"))).get());
  auto json = readJson(slotDir(1) / "save-meta.json");
  json["modifiedAt"] = 12345;
  writeJson(slotDir(1) / "save-meta.json", json);

  const auto list = m_saveManager->getSaveFileInfoList(m_hash);

  ASSERT_TRUE(list[0].hasData);
  EXPECT_EQ(list[0].lastModifiedAt, 12345);
  EXPECT_EQ(list[0].savefileMd5, "8d777f385d3dfec8815d20f7496026dc");
}

TEST_F(SaveManagerTest, SaveWithoutMetadataStillLists) {
  writeText(slotDir(2) / "savefile.srm", "copied in by hand");

  const auto list = m_saveManager->getSaveFileInfoList(m_hash);

  EXPECT_TRUE(list[1].hasData);
  EXPECT_EQ(list[1].lastModifiedAt, 0);
  EXPECT_EQ(list[1].savefileMd5, "");
}

TEST_F(SaveManagerTest, CorruptMetadataDoesNotHideTheSave) {
  const auto data = bytesOf("data");
  ASSERT_TRUE(m_saveManager->writeSaveData(m_hash, 1, Savefile(data)).get());
  writeText(slotDir(1) / "save-meta.json", "garbage");

  EXPECT_TRUE(m_saveManager->getSaveFileInfoList(m_hash)[0].hasData);
  const auto readBack = m_saveManager->readSaveData(m_hash, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), data);
}

TEST_F(SaveManagerTest, SuspendPointStateRoundTrips) {
  const auto point = makeSuspendPoint(m_hash, 1, "suspend-state-bytes");
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->state, point.state);
}

TEST_F(SaveManagerTest, SuspendPointRoundTripsRcheevosStateAndImage) {
  auto point = makeSuspendPoint(m_hash, 1, "state");
  point.retroachievementsState = uBytesOf("rcheevos-bytes");
  point.image.pngData = uBytesOf("fake-png-bytes");

  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->retroachievementsState, point.retroachievementsState);
  EXPECT_EQ(readBack->image.pngData, point.image.pngData);
}

TEST_F(SaveManagerTest, SuspendPointOmitsOptionalFilesWhenEmpty) {
  const auto point = makeSuspendPoint(m_hash, 1, "state-only");
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_TRUE(readBack->retroachievementsState.empty());
  EXPECT_TRUE(readBack->image.pngData.empty());
}

TEST_F(SaveManagerTest, SuspendPointMetadataRecordsTheState) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "state"));

  const auto json = readJson(pointDir(1, 1) / "point-meta.json");
  EXPECT_EQ(json.at("version"), 1);
  EXPECT_TRUE(isUuid(json.at("uuid").get<std::string>())) << json.at("uuid");
  EXPECT_EQ(json.at("md5"), "9ed39e2ea931586b6a985a6942ef573e");
  EXPECT_EQ(json.at("locked"), false);
  EXPECT_GT(json.at("modifiedAt").get<int64_t>(), 0);
}

TEST_F(SaveManagerTest, SuspendPointSlotIsItsFolderNumber) {
  const auto point = makeSuspendPoint(m_hash, 2, "state");
  m_saveManager->writeSuspendPoint(m_hash, 2, 1, point);

  EXPECT_TRUE(fs::exists(m_tempDir / "default" / m_hash / "slot2" / "suspendpoints" / "slot1" / "suspendpoint.state"));
}

TEST_F(SaveManagerTest, SuspendPointsInDifferentSuspendPointSlotsDoNotCollide) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "first"));
  m_saveManager->writeSuspendPoint(m_hash, 1, 2, makeSuspendPoint(m_hash, 1, "second"));

  const auto first = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  const auto second = m_saveManager->readSuspendPoint(m_hash, 1, 2);
  ASSERT_TRUE(first.has_value());
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(first->state, uBytesOf("first"));
  EXPECT_EQ(second->state, uBytesOf("second"));
}

TEST_F(SaveManagerTest, SuspendPointsInDifferentSaveSlotsDoNotCollide) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "slot-one"));
  m_saveManager->writeSuspendPoint(m_hash, 2, 1, makeSuspendPoint(m_hash, 2, "slot-two"));

  const auto first = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  const auto second = m_saveManager->readSuspendPoint(m_hash, 2, 1);
  ASSERT_TRUE(first.has_value());
  ASSERT_TRUE(second.has_value());
  EXPECT_EQ(first->state, uBytesOf("slot-one"));
  EXPECT_EQ(second->state, uBytesOf("slot-two"));
}

TEST_F(SaveManagerTest, LockedSuspendPointIsNotWritten) {
  auto point = makeSuspendPoint(m_hash, 1, "should-not-persist");
  point.locked = true;
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  EXPECT_FALSE(m_saveManager->readSuspendPoint(m_hash, 1, 1).has_value());
}

TEST_F(SaveManagerTest, SuspendPointSlotZeroIsNotWritten) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 0, makeSuspendPoint(m_hash, 1, "state"));

  EXPECT_FALSE(fs::exists(slotDir(1) / "suspendpoints"));
}

TEST_F(SaveManagerTest, SuspendPointSlotZeroIsNotRead) {
  writeText(pointDir(1, 0) / "suspendpoint.state", "zero");
  writeText(pointDir(1, 1) / "suspendpoint.state", "one");

  EXPECT_FALSE(m_saveManager->readSuspendPoint(m_hash, 1, 0).has_value());
}

TEST_F(SaveManagerTest, SuspendPointSlotZeroIsNotDeleted) {
  writeText(pointDir(1, 0) / "suspendpoint.state", "zero");
  writeText(pointDir(1, 1) / "suspendpoint.state", "one");

  m_saveManager->deleteSuspendPoint(m_hash, 1, 0);

  EXPECT_TRUE(fs::exists(pointDir(1, 0) / "suspendpoint.state"));
  EXPECT_TRUE(fs::exists(pointDir(1, 1) / "suspendpoint.state"));
}

TEST_F(SaveManagerTest, ReadingMissingSuspendPointReturnsNullopt) {
  EXPECT_FALSE(m_saveManager->readSuspendPoint(m_hash, 1, 1).has_value());
}

TEST_F(SaveManagerTest, DeletedSuspendPointNoLongerReads) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "state"));
  ASSERT_TRUE(m_saveManager->readSuspendPoint(m_hash, 1, 1).has_value());

  m_saveManager->deleteSuspendPoint(m_hash, 1, 1);
  EXPECT_FALSE(m_saveManager->readSuspendPoint(m_hash, 1, 1).has_value());
}

TEST_F(SaveManagerTest, DeletingASuspendPointRemovesItsFolder) {
  auto point = makeSuspendPoint(m_hash, 1, "state");
  point.image.pngData = uBytesOf("png");
  point.retroachievementsState = uBytesOf("rcheevos");
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  m_saveManager->deleteSuspendPoint(m_hash, 1, 1);

  EXPECT_FALSE(fs::exists(pointDir(1, 1)));
}

TEST_F(SaveManagerTest, DeletingOneSuspendPointLeavesOthers) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "keep"));
  m_saveManager->writeSuspendPoint(m_hash, 1, 2, makeSuspendPoint(m_hash, 1, "drop"));

  m_saveManager->deleteSuspendPoint(m_hash, 1, 2);

  EXPECT_TRUE(m_saveManager->readSuspendPoint(m_hash, 1, 1).has_value());
  EXPECT_FALSE(m_saveManager->readSuspendPoint(m_hash, 1, 2).has_value());
}

TEST_F(SaveManagerTest, SuspendPointCarriesLockedFlagFromMetadata) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "state"));
  auto json = readJson(pointDir(1, 1) / "point-meta.json");
  json["locked"] = true;
  writeJson(pointDir(1, 1) / "point-meta.json", json);

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_TRUE(readBack->locked);
}

TEST_F(SaveManagerTest, SuspendPointTimestampComesFromMetadata) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "state"));
  auto json = readJson(pointDir(1, 1) / "point-meta.json");
  json["modifiedAt"] = 777;
  writeJson(pointDir(1, 1) / "point-meta.json", json);

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->timestamp, 777);
}

TEST_F(SaveManagerTest, SuspendPointUsesParameterSlotNotStructField) {
  auto point = makeSuspendPoint(m_hash, 5, "state");
  point.saveSlot = 9; // deliberately disagrees with the parameter
  m_saveManager->writeSuspendPoint(m_hash, 3, 1, point);

  EXPECT_TRUE(fs::exists(pointDir(3, 1) / "suspendpoint.state"));
  EXPECT_FALSE(fs::exists(pointDir(9, 1) / "suspendpoint.state"));

  EXPECT_TRUE(m_saveManager->readSuspendPoint(m_hash, 3, 1).has_value());
}

TEST_F(SaveManagerTest, RewritingSuspendPointReplacesState) {
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "original"));
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "replacement"));

  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->state, uBytesOf("replacement"));
}

TEST_F(SaveManagerTest, RewriteWithoutScreenshotRemovesTheOldOne) {
  auto point = makeSuspendPoint(m_hash, 1, "state");
  point.image.pngData = uBytesOf("old-png");
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "new-state"));

  EXPECT_FALSE(fs::exists(pointDir(1, 1) / "screenshot.png"));
  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_TRUE(readBack->image.pngData.empty());
}

TEST_F(SaveManagerTest, RewriteWithoutRcheevosStateRemovesTheOldOne) {
  auto point = makeSuspendPoint(m_hash, 1, "state");
  point.retroachievementsState = uBytesOf("old-rcheevos");
  m_saveManager->writeSuspendPoint(m_hash, 1, 1, point);

  m_saveManager->writeSuspendPoint(m_hash, 1, 1, makeSuspendPoint(m_hash, 1, "new-state"));

  EXPECT_FALSE(fs::exists(pointDir(1, 1) / "rcheevos.state"));
  const auto readBack = m_saveManager->readSuspendPoint(m_hash, 1, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_TRUE(readBack->retroachievementsState.empty());
}

TEST_F(SaveManagerTest, TransferMovesSavesToTheSurvivingHash) {
  const auto data = bytesOf("disc-two-save");
  ASSERT_TRUE(m_saveManager->writeSaveData("discTwoHash", 1, Savefile(data)).get());

  EXPECT_TRUE(m_saveManager->transferSaves("discTwoHash", "discOneHash"));

  const auto moved = m_saveManager->readSaveData("discOneHash", 1);
  ASSERT_TRUE(moved.has_value());
  EXPECT_EQ(moved->getSaveRamData(), data);

  EXPECT_FALSE(m_saveManager->readSaveData("discTwoHash", 1).has_value());
}

TEST_F(SaveManagerTest, TransferMovesMetadataWithTheSave) {
  ASSERT_TRUE(m_saveManager->writeSaveData("discTwoHash", 1, Savefile(bytesOf("disc-two-save"))).get());
  const auto uuid = readJson(m_tempDir / "default" / "discTwoHash" / "slot1" / "save-meta.json").at("uuid");

  ASSERT_TRUE(m_saveManager->transferSaves("discTwoHash", "discOneHash"));

  const auto moved = m_tempDir / "default" / "discOneHash" / "slot1" / "save-meta.json";
  ASSERT_TRUE(fs::exists(moved));
  EXPECT_EQ(readJson(moved).at("uuid"), uuid);
}

TEST_F(SaveManagerTest, TransferDoesNotOverwriteAnExistingSlot) {
  const auto keep = bytesOf("keep-me");
  const auto other = bytesOf("other-save");
  ASSERT_TRUE(m_saveManager->writeSaveData("discOneHash", 1, Savefile(keep)).get());
  ASSERT_TRUE(m_saveManager->writeSaveData("discTwoHash", 1, Savefile(other)).get());

  m_saveManager->transferSaves("discTwoHash", "discOneHash");

  const auto survivor = m_saveManager->readSaveData("discOneHash", 1);
  ASSERT_TRUE(survivor.has_value());
  EXPECT_EQ(survivor->getSaveRamData(), keep);

  const auto stranded = m_saveManager->readSaveData("discTwoHash", 1);
  ASSERT_TRUE(stranded.has_value());
  EXPECT_EQ(stranded->getSaveRamData(), other);
}

TEST_F(SaveManagerTest, TransferOfNothingIsHarmless) {
  EXPECT_FALSE(m_saveManager->transferSaves("neverSeen", "alsoNeverSeen"));
  EXPECT_FALSE(m_saveManager->transferSaves("sameHash", "sameHash"));
  EXPECT_FALSE(m_saveManager->transferSaves("", "somewhere"));
}

TEST_F(SaveManagerTest, OldLayoutSaveMovesIntoTheProfile) {
  writeText(m_tempDir / OLD_HASH / "slot1" / "savefile.srm", "old-save");

  reopen();

  const auto readBack = m_saveManager->readSaveData(OLD_HASH, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), bytesOf("old-save"));
  EXPECT_FALSE(fs::exists(m_tempDir / OLD_HASH));
}

TEST_F(SaveManagerTest, OldLayoutSuspendPointMovesIntoTheProfile) {
  writeText(m_tempDir / OLD_HASH / "slot2" / "suspendpoints" / "slot3" / "suspendpoint.state", "old-state");

  reopen();

  const auto readBack = m_saveManager->readSuspendPoint(OLD_HASH, 2, 3);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->state, uBytesOf("old-state"));
}

TEST_F(SaveManagerTest, MovedSaveGetsMetadata) {
  writeText(m_tempDir / OLD_HASH / "slot1" / "savefile.srm", "old-save");

  reopen();

  const auto json = readJson(m_tempDir / "default" / OLD_HASH / "slot1" / "save-meta.json");
  EXPECT_TRUE(isUuid(json.at("uuid").get<std::string>())) << json.at("uuid");
  EXPECT_EQ(json.at("md5"), "");
  EXPECT_GT(json.at("createdAt").get<int64_t>(), 0);
  EXPECT_EQ(json.at("createdAt"), json.at("modifiedAt"));
}

TEST_F(SaveManagerTest, MovedSuspendPointGetsMetadata) {
  writeText(m_tempDir / OLD_HASH / "slot1" / "suspendpoints" / "slot1" / "suspendpoint.state", "old-state");

  reopen();

  const auto json =
      readJson(m_tempDir / "default" / OLD_HASH / "slot1" / "suspendpoints" / "slot1" / "point-meta.json");
  EXPECT_TRUE(isUuid(json.at("uuid").get<std::string>())) << json.at("uuid");
  EXPECT_EQ(json.at("md5"), "");
  EXPECT_EQ(json.at("locked"), false);
  EXPECT_GT(json.at("modifiedAt").get<int64_t>(), 0);
}

TEST_F(SaveManagerTest, FoldersThatAreNotOldSavesStayPut) {
  constexpr auto UPPERCASE_HASH = "0123456789ABCDEF0123456789ABCDEF";
  writeText(m_tempDir / "notahash" / "slot1" / "savefile.srm", "a");
  writeText(m_tempDir / UPPERCASE_HASH / "slot1" / "savefile.srm", "b");
  writeText(m_tempDir / OLD_HASH / "notes.txt", "c");
  writeText(m_tempDir / "shared" / "core.srm", "d");

  reopen();

  EXPECT_TRUE(fs::exists(m_tempDir / "notahash" / "slot1" / "savefile.srm"));
  EXPECT_TRUE(fs::exists(m_tempDir / UPPERCASE_HASH / "slot1" / "savefile.srm"));
  EXPECT_TRUE(fs::exists(m_tempDir / OLD_HASH / "notes.txt"));
  EXPECT_TRUE(fs::exists(m_tempDir / "shared" / "core.srm"));
  EXPECT_FALSE(fs::exists(m_tempDir / "default" / "notahash"));
  EXPECT_FALSE(fs::exists(m_tempDir / "default" / OLD_HASH));
}

TEST_F(SaveManagerTest, SaveAlreadyInTheProfileIsKept) {
  ASSERT_TRUE(m_saveManager->writeSaveData(OLD_HASH, 1, Savefile(bytesOf("new-save"))).get());
  writeText(m_tempDir / OLD_HASH / "slot1" / "savefile.srm", "old-save");

  reopen();

  const auto readBack = m_saveManager->readSaveData(OLD_HASH, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), bytesOf("new-save"));
  EXPECT_TRUE(fs::exists(m_tempDir / OLD_HASH / "slot1" / "savefile.srm"));
}

TEST_F(SaveManagerTest, SetSaveDirectoryMovesOldLayoutSaves) {
  const auto elsewhere = m_tempDir / "elsewhere";
  writeText(elsewhere / OLD_HASH / "slot1" / "savefile.srm", "old-save");

  m_saveManager->setSaveDirectory(elsewhere.string());

  EXPECT_TRUE(fs::exists(elsewhere / "default" / OLD_HASH / "slot1" / "savefile.srm"));
  const auto readBack = m_saveManager->readSaveData(OLD_HASH, 1);
  ASSERT_TRUE(readBack.has_value());
  EXPECT_EQ(readBack->getSaveRamData(), bytesOf("old-save"));
}

TEST_F(SaveManagerTest, MovedSaveIsNotRewrittenByUnchangedData) {
  const auto oldFile = m_tempDir / OLD_HASH / "slot1" / "savefile.srm";
  writeText(oldFile, "old-save");
  const auto yesterday = fs::last_write_time(oldFile) - std::chrono::hours(24);
  fs::last_write_time(oldFile, yesterday);
  reopen();
  const auto saveFile = m_tempDir / "default" / OLD_HASH / "slot1" / "savefile.srm";

  ASSERT_TRUE(m_saveManager->writeSaveData(OLD_HASH, 1, Savefile(bytesOf("old-save"))).get());

  EXPECT_EQ(fs::last_write_time(saveFile), yesterday);
  EXPECT_EQ(readJson(saveFile.parent_path() / "save-meta.json").at("md5"), "b3fc306589818641d3a619c8abf46047");
}

} // namespace firelight::saves

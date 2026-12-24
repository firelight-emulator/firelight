#include "achievements/gui/retro_achievements_game_item.hpp"

#include "fake_achievement_service.hpp"
#include "library/sqlite_user_library.hpp"

#include <firelight/platforms/platform_id.hpp>

#include <gtest/gtest.h>

namespace firelight::achievements {

class RetroAchievementsGameItemTest : public testing::Test, ServiceAccessor {
protected:
  void SetUp() override {
    m_previousLibrary = getLibraryService();
    firelight::ServiceAccessor::setLibraryService(&library);
    firelight::ServiceAccessor::setAchievementService(&service);

    library::RomFileInfo rom{.m_fileSizeBytes = 1,
                             .m_filePath = "game.gb",
                             .m_fileMd5 = "hash",
                             .m_platformId = platforms::PLATFORM_ID_GAMEBOY,
                             .m_contentHash = "hash"};
    ASSERT_TRUE(library.create(rom));

    service.account.current = UserProfile{.username = "player"};
    service.data.games["hash"] = {
        .title = "Coin Game",
        .sets = {{.setId = 1, .title = "Coin Game", .numAchievements = 2, .numEarned = 2, .numEarnedHardcore = 1},
                 {.setId = 2, .type = SetType::Bonus, .title = "Speedrun", .numAchievements = 1},
                 {.setId = 3, .type = SetType::Bonus, .title = "Empty"}}};
    service.data.achievements[1] = {{.id = 10, .title = "First", .earnedAt = EARNED, .earnedHardcoreAt = EARNED},
                                    {.id = 11, .title = "Second", .earnedAt = EARNED}};
    service.data.achievements[2] = {{.id = 20, .title = "Fast"}};
  }

  void TearDown() override {
    firelight::ServiceAccessor::setAchievementService(nullptr);
    firelight::ServiceAccessor::setLibraryService(m_previousLibrary);
  }

  static std::vector<bool> earnedIn(const AchievementSetItem &set) {
    std::vector<bool> earned;
    const auto *achievements = set.getAchievements();
    for (int row = 0; row < achievements->rowCount(); ++row) {
      earned.push_back(achievements->data(achievements->index(row, 0), gui::AchievementListModel::Earned).toBool());
    }
    return earned;
  }

  static constexpr std::chrono::system_clock::time_point EARNED{std::chrono::seconds{1'700'000'000}};

  library::SqliteUserLibrary library{":memory:", "."};
  FakeAchievementService service;

private:
  library::IUserLibrary *m_previousLibrary = nullptr;
};

TEST_F(RetroAchievementsGameItemTest, EverySetWithAchievementsIsListed) {
  RetroAchievementsGameItem game;
  game.setContentHash("hash");

  const auto sets = game.getAchievementSets();
  ASSERT_EQ(sets.size(), 2);
  EXPECT_EQ(sets[0]->property("name").toString(), "Core Achievements");
  EXPECT_EQ(sets[0]->property("numAchievements").toInt(), 2);
  EXPECT_EQ(sets[0]->property("numEarned").toInt(), 2);
  EXPECT_EQ(sets[0]->property("numEarnedHardcore").toInt(), 1);
  EXPECT_EQ(sets[0]->getAchievements()->rowCount(), 2);
  EXPECT_EQ(sets[1]->property("name").toString(), "Speedrun");
  EXPECT_EQ(sets[1]->getAchievements()->rowCount(), 1);
}

TEST_F(RetroAchievementsGameItemTest, HardcoreReachesTheSetsWhicheverIsSetFirst) {
  RetroAchievementsGameItem hashFirst;
  hashFirst.setContentHash("hash");
  EXPECT_EQ(earnedIn(*hashFirst.getAchievementSets()[0]), (std::vector{true, true}));
  hashFirst.setHardcore(true);

  RetroAchievementsGameItem hardcoreFirst;
  hardcoreFirst.setHardcore(true);
  hardcoreFirst.setContentHash("hash");

  EXPECT_EQ(earnedIn(*hashFirst.getAchievementSets()[0]), (std::vector{true, false}));
  EXPECT_EQ(earnedIn(*hardcoreFirst.getAchievementSets()[0]), (std::vector{true, false}));
}

TEST_F(RetroAchievementsGameItemTest, NothingIsListedWhileSignedOut) {
  service.account.current.reset();

  RetroAchievementsGameItem game;
  game.setContentHash("hash");

  EXPECT_TRUE(game.getAchievementSets().isEmpty());
}

} // namespace firelight::achievements

#include "achievements_test.hpp"

#include <algorithm>
#include <optional>

namespace firelight::achievements {

class AchievementDataTest : public AchievementsTest {
protected:
  const IAchievementData &data() { return service().getData(); }

  std::optional<AchievementInfo> achievement(const unsigned id, const unsigned setId = CORE_SET,
                                             const std::string &username = USERNAME) {
    const auto all = data().getAchievements(username, setId);
    const auto it = std::ranges::find(all, id, &AchievementInfo::id);
    return it == all.end() ? std::nullopt : std::optional{*it};
  }

  bool shownAsEarned(const unsigned id) {
    return waitUntil([&] {
      const auto found = achievement(id);
      return found && found->earnedAt.has_value();
    });
  }

  EventRecorder events;
};

TEST_F(AchievementDataTest, LoadedGameShowsInTheQueries) {
  ASSERT_TRUE(signIn().has_value());

  startGame();

  const auto game = data().getGameSummary(USERNAME, GAME_HASH);
  ASSERT_TRUE(game.has_value());
  EXPECT_EQ(game->gameId, GAME_ID);
  ASSERT_EQ(game->sets.size(), 2u);
  EXPECT_EQ(game->sets[0].numAchievements, 3u);
  EXPECT_EQ(data().getAchievements(USERNAME, CORE_SET).size(), 3u);
}

TEST_F(AchievementDataTest, QueriesAgreeWithTheLoadedGame) {
  server.giveUnlock(USERNAME, SECOND_CORE, true);
  server.giveUnlock(USERNAME, BONUS, false);
  ASSERT_TRUE(signIn().has_value());

  startGame();

  const auto loaded = session().getLoadedGame();
  const auto queried = data().getGameSummary(USERNAME, GAME_HASH);
  ASSERT_TRUE(loaded.has_value());
  ASSERT_TRUE(queried.has_value());
  EXPECT_EQ(queried->title, loaded->title);
  ASSERT_EQ(queried->sets.size(), loaded->sets.size());
  for (size_t i = 0; i < loaded->sets.size(); ++i) {
    EXPECT_EQ(queried->sets[i].setId, loaded->sets[i].setId);
    EXPECT_EQ(queried->sets[i].type, loaded->sets[i].type);
    EXPECT_EQ(queried->sets[i].title, loaded->sets[i].title);
    EXPECT_EQ(queried->sets[i].iconUrl, loaded->sets[i].iconUrl);
    EXPECT_EQ(queried->sets[i].numAchievements, loaded->sets[i].numAchievements);
    EXPECT_EQ(queried->sets[i].numEarned, loaded->sets[i].numEarned);
    EXPECT_EQ(queried->sets[i].numEarnedHardcore, loaded->sets[i].numEarnedHardcore);
    EXPECT_EQ(queried->sets[i].points, loaded->sets[i].points);
    EXPECT_EQ(queried->sets[i].pointsEarned, loaded->sets[i].pointsEarned);
    EXPECT_EQ(queried->sets[i].pointsEarnedHardcore, loaded->sets[i].pointsEarnedHardcore);
  }
}

TEST_F(AchievementDataTest, UnlockShowsInTheQueries) {
  ASSERT_TRUE(signIn().has_value());
  startGame();

  unlock(FIRST_CORE);

  ASSERT_TRUE(shownAsEarned(FIRST_CORE));
  EXPECT_FALSE(achievement(FIRST_CORE)->earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataTest, HardcoreUnlockShowsAsHardcore) {
  ASSERT_TRUE(signIn().has_value());
  startGame(GAME_HASH, true);

  unlock(FIRST_CORE);

  ASSERT_TRUE(shownAsEarned(FIRST_CORE));
  EXPECT_TRUE(achievement(FIRST_CORE)->earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataTest, OfflineUnlockShowsInTheQueries) {
  ASSERT_TRUE(signIn().has_value());
  startGame();

  dropConnectionAndUnlock(FIRST_CORE);

  EXPECT_TRUE(shownAsEarned(FIRST_CORE));
}

TEST_F(AchievementDataTest, ClosingAHardcoreGameWithUnsentUnlocksShowsThemAsCasual) {
  ASSERT_TRUE(signIn().has_value());
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_TRUE(waitUntil([&] {
    const auto found = achievement(FIRST_CORE);
    return found && found->earnedHardcoreAt.has_value();
  }));

  endGame();

  const auto found = achievement(FIRST_CORE);
  ASSERT_TRUE(found.has_value());
  EXPECT_TRUE(found->earnedAt.has_value());
  EXPECT_FALSE(found->earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataTest, UnlockPublishesThatItsGameChanged) {
  ASSERT_TRUE(signIn().has_value());
  startGame();
  events.clear();

  unlock(FIRST_CORE);

  ASSERT_TRUE(events.waitFor<AchievementDataChangedEvent>());
  EXPECT_EQ(events.last<AchievementDataChangedEvent>()->gameId, GAME_ID);
}

TEST_F(AchievementDataTest, GameLoadedOnceStillShowsOffline) {
  ASSERT_TRUE(signIn().has_value());
  startGame();
  endGame();
  server.disconnect();

  restartService();

  ASSERT_TRUE(signInWithSavedToken());
  const auto game = data().getGameSummary(USERNAME, GAME_HASH);
  ASSERT_TRUE(game.has_value());
  EXPECT_EQ(game->gameId, GAME_ID);
}

TEST_F(AchievementDataTest, EachPlayerSeesTheirOwnUnlocks) {
  server.addUser({.username = "Someone", .password = "letmein"});
  server.giveUnlock("Someone", FIRST_CORE, true);
  ASSERT_TRUE(signIn("Someone", "letmein").has_value());
  startGame();
  endGame();
  account().signOut();

  ASSERT_TRUE(signIn().has_value());
  startGame();

  const auto mine = achievement(FIRST_CORE);
  const auto theirs = achievement(FIRST_CORE, CORE_SET, "Someone");
  ASSERT_TRUE(mine.has_value());
  ASSERT_TRUE(theirs.has_value());
  EXPECT_FALSE(mine->earnedAt.has_value());
  EXPECT_TRUE(theirs->earnedHardcoreAt.has_value());
}

} // namespace firelight::achievements

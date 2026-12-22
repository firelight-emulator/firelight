#include "achievements_test.hpp"

#include <SQLiteCpp/Database.h>
#include <algorithm>
#include <optional>
#include <string>

namespace firelight::achievements {

namespace {

constexpr unsigned COLLECT_GAME = 5700;
constexpr unsigned COLLECT_SET = 5701;
constexpr unsigned COINS = 5710;
constexpr unsigned STARS = 5711;
constexpr unsigned PLAIN = 5712;
constexpr unsigned COINS_ADDRESS = 0x300;
constexpr unsigned STARS_ADDRESS = 0x301;
const std::string COLLECT_HASH = "aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa";
const std::string OTHER_PLAYER = "Someone";
const std::string OTHER_PASSWORD = "letmein";

constexpr std::chrono::milliseconds SHORT_INTERVAL{300};

} // namespace

class ProgressTest : public AchievementsTest {
protected:
  ProgressTest() {
    server.addGame(COLLECT_GAME, "Collectathon")
        .set(COLLECT_SET, SetType::Core)
        .achievement({.id = COINS, .points = 10, .memAddr = "M:0xH0300=10"})
        .achievement({.id = STARS, .points = 10, .memAddr = "M:0xH0301=20"})
        .achievement(PLAIN, 5)
        .hash(COLLECT_HASH);
    server.addUser({.username = OTHER_PLAYER, .password = OTHER_PASSWORD});
  }

  void startCollecting() {
    if (!signIn().has_value()) {
      ADD_FAILURE() << "Signing in failed";
    }
    startGame(COLLECT_HASH);
  }

  std::optional<Progress> progressOf(const unsigned id, const std::string &username = USERNAME) {
    const auto all = service().getData().getAchievements(username, COLLECT_SET);
    const auto it = std::ranges::find(all, id, &AchievementInfo::id);
    if (it == all.end()) {
      ADD_FAILURE() << "No achievement " << id;
      return std::nullopt;
    }
    return it->progress;
  }

  std::string shown(const unsigned id, const std::string &username = USERNAME) {
    const auto progress = progressOf(id, username);
    return progress ? progress->text : "nothing";
  }

  bool framesUntilShown(const unsigned id, const std::string &text) {
    return framesUntil([&] { return shown(id) == text; });
  }

  bool idleUntilShown(const unsigned id, const std::string &text) {
    return idleUntil([&] { return shown(id) == text; });
  }
};

TEST_F(ProgressTest, ProgressIsSavedWhenTheGameCloses) {
  startCollecting();

  memory.set(COINS_ADDRESS, 3);
  frame();
  endGame();

  const auto saved = progressOf(COINS);
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->value, 3u);
  EXPECT_EQ(saved->target, 10u);
  EXPECT_EQ(saved->text, "3/10");
}

TEST_F(ProgressTest, ProgressWaitsForTheInterval) {
  startCollecting();

  memory.set(COINS_ADDRESS, 3);
  frame();
  frame();

  EXPECT_EQ(shown(COINS), "nothing");
}

TEST_F(ProgressTest, ProgressIsSavedWhileTheGameRuns) {
  progressInterval = std::chrono::milliseconds(50);
  startCollecting();

  memory.set(COINS_ADDRESS, 3);

  EXPECT_TRUE(framesUntilShown(COINS, "3/10"));
}

TEST_F(ProgressTest, NextSaveWaitsAFullInterval) {
  progressInterval = SHORT_INTERVAL;
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  ASSERT_TRUE(framesUntilShown(COINS, "3/10"));

  memory.set(COINS_ADDRESS, 4);
  frame();

  EXPECT_EQ(shown(COINS), "3/10");
  EXPECT_TRUE(framesUntilShown(COINS, "4/10"));
}

TEST_F(ProgressTest, IdleSavesProgressWhenItsDue) {
  progressInterval = SHORT_INTERVAL;
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  ASSERT_TRUE(framesUntilShown(COINS, "3/10"));

  memory.set(COINS_ADDRESS, 4);
  frame();
  ASSERT_EQ(shown(COINS), "3/10");

  EXPECT_TRUE(idleUntilShown(COINS, "4/10"));
}

TEST_F(ProgressTest, FailedSaveIsTriedAgain) {
  progressInterval = std::chrono::milliseconds(0);
  startCollecting();
  SQLite::Database other(databasePath().string(), SQLite::OPEN_READWRITE, 5000);

  other.exec("ALTER TABLE progress RENAME TO hidden");
  memory.set(COINS_ADDRESS, 3);
  frame();
  other.exec("ALTER TABLE hidden RENAME TO progress");
  ASSERT_EQ(shown(COINS), "0/10");

  frame();

  EXPECT_EQ(shown(COINS), "3/10");
}

TEST_F(ProgressTest, DropToZeroIsSaved) {
  progressInterval = std::chrono::milliseconds(0);
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();
  ASSERT_EQ(shown(COINS), "3/10");

  memory.set(COINS_ADDRESS, 0);
  frame();

  EXPECT_EQ(shown(COINS), "0/10");
}

TEST_F(ProgressTest, EveryCounterThatMovedIsSaved) {
  startCollecting();

  memory.set(COINS_ADDRESS, 3);
  memory.set(STARS_ADDRESS, 7);
  frame();
  endGame();

  EXPECT_EQ(shown(COINS), "3/10");
  EXPECT_EQ(shown(STARS), "7/20");
}

TEST_F(ProgressTest, AchievementWithoutACounterHasNoProgress) {
  startCollecting();

  endGame();

  EXPECT_EQ(shown(PLAIN), "nothing");
}

TEST_F(ProgressTest, UnknownProgressAfterALoadLeavesTheSavedValue) {
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();
  endGame();
  ASSERT_EQ(shown(COINS), "3/10");

  memory.set(COINS_ADDRESS, 5);
  beginGame(COLLECT_HASH);
  ASSERT_TRUE(idleUntil([this] { return session().getLoadResult().has_value(); }));
  endGame();

  EXPECT_EQ(shown(COINS), "3/10");
}

TEST_F(ProgressTest, UnknownProgressAfterAResetLeavesTheSavedValue) {
  progressInterval = std::chrono::milliseconds(0);
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();
  ASSERT_EQ(shown(COINS), "3/10");

  session().reset();
  endGame();

  EXPECT_EQ(shown(COINS), "3/10");
}

TEST_F(ProgressTest, SwitchingGamesSavesTheFirstGamesProgress) {
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();

  startGame(GAME_HASH);

  EXPECT_EQ(shown(COINS), "3/10");
}

TEST_F(ProgressTest, SigningOutSavesProgressFirst) {
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();

  account().signOut();

  EXPECT_EQ(shown(COINS), "3/10");
}

TEST_F(ProgressTest, ProgressBelongsToThePlayerWhoPlayed) {
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();

  endGame();

  EXPECT_EQ(shown(COINS, OTHER_PLAYER), "nothing");
}

TEST_F(ProgressTest, NextPlayerGetsTheirOwnProgress) {
  startCollecting();
  memory.set(COINS_ADDRESS, 3);
  frame();
  account().signOut();
  ASSERT_TRUE(signIn(OTHER_PLAYER, OTHER_PASSWORD).has_value());

  startGame(COLLECT_HASH);
  endGame();

  EXPECT_EQ(shown(COINS, OTHER_PLAYER), "3/10");
}

} // namespace firelight::achievements

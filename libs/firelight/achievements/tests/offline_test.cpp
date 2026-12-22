#include "achievements_test.hpp"

#include <thread>

namespace firelight::achievements {

class OfflineTest : public AchievementsTest {
protected:
  void SetUp() override { ASSERT_TRUE(signIn().has_value()); }
};

TEST_F(OfflineTest, GameNeverLoadedOnlineIsNotAvailableOffline) {
  server.disconnect();

  startGame();

  EXPECT_EQ(session().getLoadResult(), LoadResult::NotAvailableOffline);
  ASSERT_TRUE(events.waitFor<GameLoadFailedEvent>());
  EXPECT_EQ(events.last<GameLoadFailedEvent>()->reason, LoadResult::NotAvailableOffline);
}

TEST_F(OfflineTest, GameLoadsOfflineFromItsSavedData) {
  startGame();
  endGame();
  restartService();
  ASSERT_TRUE(waitUntil([this] { return account().user().has_value(); }));
  server.disconnect();

  startGame();

  EXPECT_EQ(session().getLoadResult(), LoadResult::Loaded);
  const auto game = session().getLoadedGame();
  ASSERT_TRUE(game.has_value());
  EXPECT_EQ(game->gameId, GAME_ID);
  EXPECT_EQ(game->sets.size(), 2u);
}

TEST_F(OfflineTest, UnknownGameStaysUnknownOffline) {
  startGame(UNKNOWN_HASH);
  endGame();
  restartService();
  ASSERT_TRUE(waitUntil([this] { return account().user().has_value(); }));
  server.disconnect();

  startGame(UNKNOWN_HASH);

  EXPECT_EQ(session().getLoadResult(), LoadResult::UnknownGame);
}

TEST_F(OfflineTest, UnlocksFromAnEarlierOfflineGameShowWhenItLoadsAgain) {
  startGame();
  endGame();
  server.disconnect();
  startGame();
  unlock(FIRST_CORE);
  endGame();

  startGame();

  ASSERT_TRUE(session().getLoadedGame().has_value());
  EXPECT_EQ(session().getLoadedGame()->sets.at(0).numEarned, 1u);
}

TEST_F(OfflineTest, UnlockResetBeforeAnotherHashWasLoadedIsNotEarned) {
  const std::string sharedHash = "33333333333333333333333333333333";
  GameBuilder(server, GAME_ID).hash(sharedHash, {CORE_SET});
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  startGame();
  endGame();
  server.resetUnlock(USERNAME, FIRST_CORE);
  startGame(sharedHash);
  endGame();
  server.disconnect();

  startGame();

  const auto game = session().getLoadedGame();
  ASSERT_TRUE(game.has_value());
  EXPECT_EQ(game->sets.front().numEarned, 0u);
}

TEST_F(OfflineTest, UnlockWhileOfflineIsStillPublished) {
  startGame();

  dropConnectionAndUnlock(SECOND_CORE);

  ASSERT_TRUE(events.has<AchievementUnlockedEvent>());
  EXPECT_EQ(events.last<AchievementUnlockedEvent>()->achievement.id, SECOND_CORE);
}

TEST_F(OfflineTest, UnlockWhileOfflineKeepsTheScore) {
  startGame();

  dropConnectionAndUnlock(SECOND_CORE);

  EXPECT_TRUE(
      waitUntil([this] { return account().user()->casualScore == SOFTCORE_SCORE + server.pointsOf(SECOND_CORE); }));
  EXPECT_EQ(account().user()->score, SCORE);
}

TEST_F(OfflineTest, CompletingASetOfflinePublishesSetCompleted) {
  startGame();

  dropConnectionAndUnlock(BONUS);

  ASSERT_TRUE(framesUntil([this] { return events.has<SetCompletedEvent>(); }));
  EXPECT_EQ(events.last<SetCompletedEvent>()->set.setId, BONUS_SET);
}

TEST_F(OfflineTest, CompletingTheGameOfflinePublishesGameCompleted) {
  startGame();
  unlock(FIRST_CORE);
  unlock(SECOND_CORE);
  ASSERT_TRUE(server.waitForAwards(2));

  dropConnectionAndUnlock(THIRD_CORE);

  ASSERT_TRUE(framesUntil([this] { return events.has<GameCompletedEvent>(); }));
  EXPECT_EQ(events.last<GameCompletedEvent>()->game.gameId, GAME_ID);
}

TEST_F(OfflineTest, GameIsNotCompletedOfflineWhileACoreAchievementIsLocked) {
  startGame();

  dropConnectionAndUnlock(FIRST_CORE);
  unlock(SECOND_CORE);

  EXPECT_FALSE(framesUntil([this] { return events.has<GameCompletedEvent>(); }, std::chrono::milliseconds(200)));
}

class SyncTest : public AchievementsTest {
protected:
  void SetUp() override { ASSERT_TRUE(signIn().has_value()); }
};

TEST_F(SyncTest, NothingIsUnsentAtFirst) { EXPECT_EQ(service().unsentUnlocks(), 0u); }

TEST_F(SyncTest, AnsweredUnlockIsNotUnsent) {
  startGame();

  unlock(FIRST_CORE);
  ASSERT_TRUE(server.waitForAwards(1));

  EXPECT_TRUE(waitUntil([this] { return service().unsentUnlocks() == 0; }));
}

TEST_F(SyncTest, UnlockWhileOfflineIsUnsent) {
  startGame();

  dropConnectionAndUnlock(FIRST_CORE);
  unlock(SECOND_CORE);

  EXPECT_EQ(service().unsentUnlocks(), 2u);
}

TEST_F(SyncTest, SyncSendsUnsentUnlocks) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_EQ(server.awards().at(0).achievementId, FIRST_CORE);
  EXPECT_EQ(server.awards().at(0).hash, GAME_HASH);
}

TEST_F(SyncTest, SentUnlockIsNoLongerUnsent) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(waitUntil([this] { return service().unsentUnlocks() == 0; }));
}

TEST_F(SyncTest, SyncSendsTheOldestUnlockFirst) {
  startGame();
  dropConnectionAndUnlock(SECOND_CORE);
  unlock(FIRST_CORE);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(2));
  EXPECT_EQ(server.awards().at(0).achievementId, SECOND_CORE);
  EXPECT_EQ(server.awards().at(1).achievementId, FIRST_CORE);
}

TEST_F(SyncTest, SyncSendsHowLongAgoTheUnlockHappened) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  std::this_thread::sleep_for(std::chrono::milliseconds(1100));
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  ASSERT_TRUE(server.awards().at(0).secondsSinceUnlock.has_value());
  EXPECT_GE(*server.awards().at(0).secondsSinceUnlock, 1u);
}

TEST_F(SyncTest, ServerSayingItIsAlreadyUnlockedCountsAsSent) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(waitUntil([this] { return service().unsentUnlocks() == 0; }));
}

TEST_F(SyncTest, HardcoreUnlockSentBeforeTheGameEndsStaysHardcore) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(server.awards().at(0).hardcore);
}

TEST_F(SyncTest, HardcoreUnlockStillUnsentWhenTheGameEndsIsSentAsSoftcore) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  endGame();
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_FALSE(server.awards().at(0).hardcore);
}

TEST_F(SyncTest, HardcoreUnlockLeftUnsentByACrashIsSentAsSoftcore) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  crash();
  server.reconnect();

  restartService();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_FALSE(server.awards().at(0).hardcore);
}

TEST_F(SyncTest, SyncStopsAtAnUnlockTheServerCannotTakeYet) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  unlock(SECOND_CORE);
  server.reconnect();
  server.respondTo(ServerCall::AwardAchievement, {429, "Too Many Requests"});

  service().syncNow();

  ASSERT_TRUE(server.waitForRequests(ServerCall::AwardAchievement, 1));
  std::this_thread::sleep_for(SETTLE);
  EXPECT_EQ(server.requests(ServerCall::AwardAchievement).size(), 1u);
  EXPECT_EQ(service().unsentUnlocks(), 2u);
}

TEST_F(SyncTest, SyncGoesPastAnUnlockTheServerWillNeverTake) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  unlock(SECOND_CORE);
  server.reconnect();
  server.respondTo(ServerCall::AwardAchievement,
                   {403, R"({"Success":false,"Status":403,"Code":"unsupported_system",)"
                         R"("Error":"Cannot unlock achievements for unsupported console."})"});

  service().syncNow();

  ASSERT_TRUE(server.waitForRequests(ServerCall::AwardAchievement, 2));
  EXPECT_TRUE(waitUntil([&] { return service().unsentUnlocks() == 0; }));
}

TEST_F(SyncTest, UnsentUnlocksSurviveARestart) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);

  restartService();

  EXPECT_EQ(service().unsentUnlocks(), 1u);
}

TEST_F(SyncTest, UnsentUnlocksAreSentAfterTheNextStartup) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  server.reconnect();

  restartService();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_EQ(server.awards().at(0).achievementId, FIRST_CORE);
}

TEST_F(SyncTest, UnlocksFromBothSidesOfAnOfflineRestartReachTheServer) {
  startGame();
  unlock(FIRST_CORE);
  ASSERT_TRUE(server.waitForAwards(1));
  endGame();
  server.disconnect();

  restartService();
  ASSERT_TRUE(waitUntil([this] { return account().user().has_value(); }));
  startGame();
  ASSERT_EQ(session().getLoadResult(), LoadResult::Loaded);
  unlock(SECOND_CORE);
  server.reconnect();
  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(2));
  EXPECT_EQ(server.awards().at(1).achievementId, SECOND_CORE);
  EXPECT_FALSE(server.awards().at(1).hardcore);
}

TEST_F(SyncTest, HardcoreUnlockSentAsCasualAfterItsGameEndsMovesItsPoints) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  endGame();
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(
      waitUntil([this] { return account().user()->casualScore == SOFTCORE_SCORE + server.pointsOf(FIRST_CORE); }));
  EXPECT_EQ(account().user()->score, SCORE);
}

TEST_F(SyncTest, ScoreFollowsTheServerWhenItKeepsASentUnlockAsCasual) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  server.allowHardcore(false);
  server.reconnect();

  service().syncNow();

  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(
      waitUntil([this] { return account().user()->casualScore == SOFTCORE_SCORE + server.pointsOf(FIRST_CORE); }));
  EXPECT_EQ(account().user()->score, SCORE);
}

TEST_F(SyncTest, SentUnlockTheServerKeepsAsCasualPublishesTheNewScores) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  server.allowHardcore(false);
  server.reconnect();
  events.clear();

  service().syncNow();

  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  EXPECT_EQ(events.last<ScoresChangedEvent>()->score, SCORE);
  EXPECT_EQ(events.last<ScoresChangedEvent>()->casualScore, SOFTCORE_SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(SyncTest, SentUnlockAlreadyCountedPublishesNoScoresChange) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  server.reconnect();
  events.clear();

  service().syncNow();

  ASSERT_TRUE(waitUntil([this] { return service().unsentUnlocks() == 0; }));
  EXPECT_FALSE(events.waitFor<ScoresChangedEvent>(1, std::chrono::milliseconds(200)));
}

TEST_F(SyncTest, SignInCountsTheUnlocksNotSentYet) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);
  endGame();
  server.reconnect();
  events.clear();

  restartService();

  ASSERT_TRUE(events.waitFor<SignedInEvent>());
  EXPECT_EQ(events.last<SignedInEvent>()->user.casualScore, SOFTCORE_SCORE + server.pointsOf(FIRST_CORE));
  EXPECT_EQ(events.last<SignedInEvent>()->user.score, SCORE);
}

} // namespace firelight::achievements

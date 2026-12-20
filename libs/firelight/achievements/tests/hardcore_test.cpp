#include "achievements_test.hpp"

namespace firelight::achievements {

class HardcoreTest : public AchievementsTest {
protected:
  void SetUp() override { ASSERT_TRUE(signIn().has_value()); }
};

TEST_F(HardcoreTest, HardcoreGameIsOn) { EXPECT_EQ(startGame(GAME_HASH, true).getHardcoreState(), HardcoreState::ON); }

TEST_F(HardcoreTest, SoftcoreGameIsOff) { EXPECT_EQ(startGame().getHardcoreState(), HardcoreState::OFF); }

TEST_F(HardcoreTest, HardcoreIsOnWhileTheGameLoads) {
  server.holdRequests();

  beginGame(GAME_HASH, true);
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::ON);
}

TEST_F(HardcoreTest, LoadEventCarriesTheHardcoreState) {
  startGame(GAME_HASH, true);

  EXPECT_EQ(events.last<GameLoadedEvent>()->hardcore, HardcoreState::ON);
}

TEST_F(HardcoreTest, TurningHardcoreOnMidGameAsksForAReset) {
  startGame();

  EXPECT_TRUE(session().setHardcore(true));

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::ON);
  EXPECT_TRUE(events.has<ResetRequestedEvent>());
  ASSERT_TRUE(events.has<HardcoreStateChangedEvent>());
  EXPECT_EQ(events.last<HardcoreStateChangedEvent>()->state, HardcoreState::ON);
}

TEST_F(HardcoreTest, UnlocksAfterTheResetAreHardcore) {
  startGame();
  ASSERT_TRUE(session().setHardcore(true));
  session().reset();
  frame();

  unlock(FIRST_CORE);

  ASSERT_TRUE(events.has<AchievementUnlockedEvent>());
  EXPECT_TRUE(events.last<AchievementUnlockedEvent>()->hardcore);
  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(server.awards().at(0).hardcore);
}

TEST_F(HardcoreTest, TurningHardcoreOffMidGameNeedsNoReset) {
  startGame(GAME_HASH, true);

  EXPECT_TRUE(session().setHardcore(false));

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::OFF);
  EXPECT_FALSE(events.has<ResetRequestedEvent>());
  ASSERT_TRUE(events.has<HardcoreStateChangedEvent>());
  EXPECT_EQ(events.last<HardcoreStateChangedEvent>()->state, HardcoreState::OFF);
}

TEST_F(HardcoreTest, HardcoreCannotBeTurnedOnWhileOffline) {
  startGame();
  dropConnectionAndUnlock(FIRST_CORE);

  EXPECT_FALSE(session().setHardcore(true));

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::OFF);
  EXPECT_FALSE(events.has<ResetRequestedEvent>());
}

TEST_F(HardcoreTest, LosingTheConnectionKeepsHardcore) {
  startGame(GAME_HASH, true);

  dropConnectionAndUnlock(FIRST_CORE);

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::ON);
  EXPECT_TRUE(events.last<AchievementUnlockedEvent>()->hardcore);
}

TEST_F(HardcoreTest, GameWhoseSessionStartsOfflineRunsInSoftcore) {
  server.disconnectAt(ServerCall::StartSession);

  startGame(GAME_HASH, true);

  ASSERT_EQ(session().getLoadResult(), LoadResult::Loaded);
  EXPECT_EQ(session().getHardcoreState(), HardcoreState::OFF_WHILE_OFFLINE);
}

TEST_F(HardcoreTest, LoadEventOfAGameStartedOfflineSaysWhyHardcoreIsOff) {
  server.disconnectAt(ServerCall::StartSession);

  startGame(GAME_HASH, true);

  ASSERT_TRUE(events.has<GameLoadedEvent>());
  EXPECT_EQ(events.last<GameLoadedEvent>()->hardcore, HardcoreState::OFF_WHILE_OFFLINE);
}

TEST_F(HardcoreTest, UnlocksInAGameStartedOfflineAreSoftcore) {
  server.disconnectAt(ServerCall::StartSession);
  startGame(GAME_HASH, true);

  unlock(FIRST_CORE);

  ASSERT_TRUE(events.has<AchievementUnlockedEvent>());
  EXPECT_FALSE(events.last<AchievementUnlockedEvent>()->hardcore);
}

TEST_F(HardcoreTest, HardcoreCannotBeTurnedOnInAGameStartedOffline) {
  server.disconnectAt(ServerCall::StartSession);
  startGame();

  EXPECT_FALSE(session().setHardcore(true));

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::OFF_WHILE_OFFLINE);
}

TEST_F(HardcoreTest, SoftcoreGameAfterAHardcoreOneStartsInSoftcore) {
  startGame(GAME_HASH, true);
  unlock(FIRST_CORE);
  ASSERT_TRUE(server.waitForAwards(1));

  startGame();

  EXPECT_EQ(session().getHardcoreState(), HardcoreState::OFF);
  EXPECT_EQ(session().unconfirmedHardcoreUnlocks(), 0u);
}

TEST_F(HardcoreTest, ReplacedSessionLeavesTheNewOnesHardcoreAlone) {
  const auto replaced = service().startSession(GAME_HASH, false);
  startGame(GAME_HASH, true);

  EXPECT_FALSE(replaced->setHardcore(false));
  EXPECT_EQ(replaced->getHardcoreState(), HardcoreState::OFF);
  EXPECT_EQ(session().getHardcoreState(), HardcoreState::ON);
}

TEST_F(HardcoreTest, StartingAnotherGameDemotesTheUnsentUnlocksOfTheOneItReplaces) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_EQ(session().unconfirmedHardcoreUnlocks(), 1u);

  const auto next = service().startSession(EMPTY_GAME_HASH, false);

  EXPECT_EQ(session().unconfirmedHardcoreUnlocks(), 0u);
}

TEST_F(HardcoreTest, SigningOutDemotesTheSessionsUnsentUnlocks) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_EQ(session().unconfirmedHardcoreUnlocks(), 1u);

  account().signOut();

  EXPECT_EQ(session().unconfirmedHardcoreUnlocks(), 0u);
}

TEST_F(HardcoreTest, EndingTheGamePublishesThePointsItsUnsentUnlocksMoved) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  events.clear();

  endGame();

  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  EXPECT_EQ(events.last<ScoresChangedEvent>()->score, SCORE);
  EXPECT_EQ(events.last<ScoresChangedEvent>()->casualScore, SOFTCORE_SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(HardcoreTest, ShuttingDownMidGamePublishesNoScoresChange) {
  startGame(GAME_HASH, true);
  dropConnectionAndUnlock(FIRST_CORE);
  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  events.clear();

  crash();

  EXPECT_FALSE(events.has<ScoresChangedEvent>());
}

TEST_F(HardcoreTest, ConfirmedHardcoreUnlockIsNotUnconfirmed) {
  startGame(GAME_HASH, true);

  unlock(FIRST_CORE);
  ASSERT_TRUE(server.waitForAwards(1));

  EXPECT_TRUE(waitUntil([this] { return session().unconfirmedHardcoreUnlocks() == 0; }));
}

TEST_F(HardcoreTest, HardcoreUnlockWhileOfflineIsUnconfirmed) {
  startGame(GAME_HASH, true);

  dropConnectionAndUnlock(FIRST_CORE);
  unlock(SECOND_CORE);

  EXPECT_EQ(session().unconfirmedHardcoreUnlocks(), 2u);
}

TEST_F(HardcoreTest, CasualUnlockWhileOfflineIsNotAnUnconfirmedHardcoreUnlock) {
  startGame();

  dropConnectionAndUnlock(FIRST_CORE);

  EXPECT_EQ(session().unconfirmedHardcoreUnlocks(), 0u);
}

} // namespace firelight::achievements

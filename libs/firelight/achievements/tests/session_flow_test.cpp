#include "achievements_test.hpp"

#include <firelight/event_dispatcher.hpp>

#include <cstdlib>
#include <functional>
#include <future>
#include <iostream>
#include <memory>
#include <thread>

namespace firelight::achievements {

class SessionFlowTest : public AchievementsTest {
protected:
  static constexpr unsigned CHALLENGE = 4710;

  void SetUp() override { ASSERT_TRUE(signIn().has_value()); }

  void useShortIdleInterval() {
    idleInterval = std::chrono::milliseconds(20);
    restartService();
    ASSERT_TRUE(signInWithSavedToken());
  }

  void startChallengeGame() {
    const std::string hash = "77777777777777777777777777777777";
    server.addGame(4700, "Boss Rush")
        .set(4701, SetType::Core)
        .achievement({.id = CHALLENGE, .points = 10, .memAddr = "0xH0310=1_T:0xH0311=1"})
        .hash(hash);
    startGame(hash);
  }

  static void finishWithin(const std::function<void()> &work, const std::string &what) {
    const auto done = std::make_shared<std::promise<void>>();
    auto finished = done->get_future();
    std::thread worker([work, done] {
      work();
      done->set_value();
    });

    if (finished.wait_for(WAIT) != std::future_status::ready) {
      std::cerr << what << " never finished\n";
      std::_Exit(EXIT_FAILURE);
    }
    worker.join();
  }
};

TEST_F(SessionFlowTest, LoadsTheGameWithItsSets) {
  startGame();

  const auto loaded = events.last<GameLoadedEvent>();
  ASSERT_TRUE(loaded.has_value());
  EXPECT_EQ(loaded->game.gameId, GAME_ID);
  EXPECT_EQ(loaded->game.title, GAME_TITLE);
  ASSERT_EQ(loaded->game.sets.size(), 2u);
  EXPECT_EQ(loaded->game.sets[0].setId, CORE_SET);
  EXPECT_EQ(loaded->game.sets[0].type, SetType::Core);
  EXPECT_EQ(loaded->game.sets[0].numAchievements, 3u);
  EXPECT_EQ(loaded->game.sets[0].points, 40u);
  EXPECT_EQ(loaded->game.sets[1].setId, BONUS_SET);
  EXPECT_EQ(loaded->game.sets[1].type, SetType::Bonus);
  EXPECT_EQ(loaded->game.sets[1].title, "Bonus");
  EXPECT_EQ(loaded->game.sets[1].numAchievements, 1u);
  EXPECT_EQ(loaded->game.sets[1].points, 50u);
}

TEST_F(SessionFlowTest, LoadedGameIsLoaded) { EXPECT_EQ(startGame().getLoadResult(), LoadResult::Loaded); }

TEST_F(SessionFlowTest, LoadedGameMatchesTheLoadEvent) {
  startGame();

  const auto game = session().getLoadedGame();
  const auto loaded = events.last<GameLoadedEvent>();
  ASSERT_TRUE(game.has_value());
  ASSERT_TRUE(loaded.has_value());
  EXPECT_EQ(game->gameId, loaded->game.gameId);
  EXPECT_EQ(game->title, loaded->game.title);
  EXPECT_EQ(game->iconUrl, loaded->game.iconUrl);
  ASSERT_EQ(game->sets.size(), loaded->game.sets.size());
  for (std::size_t i = 0; i < game->sets.size(); ++i) {
    EXPECT_EQ(game->sets[i].setId, loaded->game.sets[i].setId);
    EXPECT_EQ(game->sets[i].numAchievements, loaded->game.sets[i].numAchievements);
  }
}

TEST_F(SessionFlowTest, NothingIsLoadedUntilTheLoadFinishes) {
  server.holdRequests();

  beginGame();
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));

  EXPECT_FALSE(session().getLoadResult().has_value());
  EXPECT_FALSE(session().getLoadedGame().has_value());
  EXPECT_FALSE(events.has<GameLoadedEvent>());
}

TEST_F(SessionFlowTest, WaitsForTheServerUntilTheFirstFrameCanLoadTheGame) {
  server.holdRequests();
  beginGame();
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));
  EXPECT_TRUE(session().isWaitingForServer());

  server.releaseRequests();
  ASSERT_TRUE(waitUntil([this] { return !session().isWaitingForServer(); }));
  EXPECT_FALSE(session().getLoadResult().has_value());

  frame();
  EXPECT_EQ(session().getLoadResult(), LoadResult::Loaded);
}

TEST_F(SessionFlowTest, GameStartedDuringSignInWaitsForBoth) {
  credentials.saveCredentials({.username = USERNAME, .token = server.tokenOf(USERNAME)});
  server.holdRequests();
  restartService();
  beginGame();
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::Login));
  EXPECT_TRUE(session().isWaitingForServer());

  server.releaseRequests();
  ASSERT_TRUE(waitUntil([this] { return !session().isWaitingForServer(); }));

  frame();
  EXPECT_EQ(session().getLoadResult(), LoadResult::Loaded);
}

TEST_F(SessionFlowTest, SignedOutGameDoesNotWaitForTheServer) {
  account().signOut();

  beginGame();

  EXPECT_TRUE(waitUntil([this] { return !session().isWaitingForServer(); }));
  EXPECT_EQ(session().getLoadResult(), LoadResult::NotSignedIn);
}

TEST_F(SessionFlowTest, OfflineGameStopsWaitingOnceTheServerIsFoundUnreachable) {
  server.disconnect();

  beginGame();

  EXPECT_TRUE(waitUntil([this] { return !session().isWaitingForServer(); }));
}

TEST_F(SessionFlowTest, GamePausedBeforeItLoadsFinishesLoadingOnTheNextFrame) {
  useShortIdleInterval();
  server.holdRequests();
  beginGame();
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));
  frame();

  server.releaseRequests();
  std::this_thread::sleep_for(SETTLE * 4);
  EXPECT_FALSE(session().getLoadResult().has_value());

  frame();
  ASSERT_EQ(session().getLoadResult(), LoadResult::Loaded);
  frame();
  unlock(FIRST_CORE);
  EXPECT_TRUE(events.has<AchievementUnlockedEvent>());
}

TEST_F(SessionFlowTest, UnlocksAlreadyOnTheServerShowInTheLoadedGame) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, SECOND_CORE, false);

  startGame();

  const auto core = session().getLoadedGame()->sets.at(0);
  EXPECT_EQ(core.numEarned, 2u);
  EXPECT_EQ(core.numEarnedHardcore, 1u);
  EXPECT_EQ(core.pointsEarned, 15u);
  EXPECT_EQ(core.pointsEarnedHardcore, 5u);
}

TEST_F(SessionFlowTest, CoreSetComesFirstWhicheverOrderTheServerSends) {
  const std::string hash = "22222222222222222222222222222222";
  server.addGame(4300, "Bonus First")
      .set(4302, SetType::Bonus, "Extra")
      .achievement(4310, 5)
      .set(4301, SetType::Core)
      .achievement(4311, 5)
      .hash(hash);

  startGame(hash);

  const auto sets = session().getLoadedGame()->sets;
  ASSERT_EQ(sets.size(), 2u);
  EXPECT_EQ(sets[0].setId, 4301u);
  EXPECT_EQ(sets[0].type, SetType::Core);
  EXPECT_EQ(sets[1].setId, 4302u);
  EXPECT_EQ(sets[1].type, SetType::Bonus);
}

TEST_F(SessionFlowTest, HashLoadsOnlyItsOwnSets) {
  const std::string hash = "33333333333333333333333333333333";
  server.addGame(4800, "Core Only Game")
      .set(4801, SetType::Core)
      .achievement(4810, 5)
      .set(4802, SetType::Bonus, "Bonus")
      .achievement(4811, 50)
      .hash(hash, {4801});

  startGame(hash);

  const auto sets = session().getLoadedGame()->sets;
  ASSERT_EQ(sets.size(), 1u);
  EXPECT_EQ(sets[0].setId, 4801u);
}

TEST_F(SessionFlowTest, SpecialtyHashTypesItsSetAsSpecialty) {
  const std::string hash = "44444444444444444444444444444444";
  server.addGame(4400, "Specialty Game")
      .set(4401, SetType::Core)
      .achievement(4410, 5)
      .set(4402, SetType::Specialty, "Speedrun")
      .achievement(4411, 5)
      .hash(hash, {4401, 4402});

  startGame(hash);

  const auto sets = session().getLoadedGame()->sets;
  ASSERT_EQ(sets.size(), 2u);
  EXPECT_EQ(sets[0].type, SetType::Core);
  EXPECT_EQ(sets[1].type, SetType::Specialty);
}

TEST_F(SessionFlowTest, ExclusiveHashTypesItsSetAsExclusive) {
  const std::string hash = "55555555555555555555555555555555";
  server.addGame(4500, "Exclusive Game")
      .set(4501, SetType::Core)
      .achievement(4510, 5)
      .set(4502, SetType::Exclusive, "Randomizer")
      .achievement(4511, 5)
      .hash(hash, {4502});

  startGame(hash);

  const auto sets = session().getLoadedGame()->sets;
  ASSERT_EQ(sets.size(), 1u);
  EXPECT_EQ(sets[0].setId, 4502u);
  EXPECT_EQ(sets[0].type, SetType::Exclusive);
}

TEST_F(SessionFlowTest, UnknownHashFailsAsUnknownGame) {
  startGame(UNKNOWN_HASH);

  EXPECT_EQ(session().getLoadResult(), LoadResult::UnknownGame);
  EXPECT_FALSE(session().getLoadedGame().has_value());
  ASSERT_TRUE(events.waitFor<GameLoadFailedEvent>());
  EXPECT_EQ(events.last<GameLoadFailedEvent>()->reason, LoadResult::UnknownGame);
}

TEST_F(SessionFlowTest, GameWithoutAchievementsLoadsAsNoAchievements) {
  startGame(EMPTY_GAME_HASH);

  EXPECT_EQ(session().getLoadResult(), LoadResult::NoAchievements);
  EXPECT_EQ(session().getLoadedGame()->gameId, EMPTY_GAME_ID);
}

TEST_F(SessionFlowTest, StartingWhileSignedOutFailsAsNotSignedIn) {
  account().signOut();

  startGame();

  EXPECT_EQ(session().getLoadResult(), LoadResult::NotSignedIn);
  ASSERT_TRUE(events.waitFor<GameLoadFailedEvent>());
  EXPECT_EQ(events.last<GameLoadFailedEvent>()->reason, LoadResult::NotSignedIn);
  EXPECT_TRUE(server.requests(ServerCall::AchievementSets).empty());
}

TEST_F(SessionFlowTest, EndingTheSessionUnloadsTheGame) {
  startGame();

  endGame();

  EXPECT_TRUE(events.has<GameUnloadedEvent>());
}

TEST_F(SessionFlowTest, NextSessionStartedBeforeTheOldOneEndsKeepsItsGame) {
  startGame();

  startGame(EMPTY_GAME_HASH);

  EXPECT_EQ(session().getLoadResult(), LoadResult::NoAchievements);
  ASSERT_TRUE(session().getLoadedGame().has_value());
  EXPECT_EQ(session().getLoadedGame()->gameId, EMPTY_GAME_ID);
}

TEST_F(SessionFlowTest, ReplacedSessionNoLongerRunsTheGame) {
  const auto replaced = service().startSession(GAME_HASH, false);
  startGame();
  memory.set(server.triggerAddress(FIRST_CORE), 1);

  replaced->doFrame(memory);

  EXPECT_FALSE(events.has<AchievementUnlockedEvent>());
}

TEST_F(SessionFlowTest, ReplacedSessionCannotResetTheGame) {
  const auto replaced = service().startSession(GAME_HASH, false);
  startGame();

  replaced->reset();
  unlock(FIRST_CORE);

  EXPECT_TRUE(events.has<AchievementUnlockedEvent>());
}

TEST_F(SessionFlowTest, ReplacedSessionHasNoGame) {
  const auto replaced = service().startSession(GAME_HASH, false);

  startGame(EMPTY_GAME_HASH);

  EXPECT_FALSE(replaced->getLoadResult().has_value());
  EXPECT_FALSE(replaced->getLoadedGame().has_value());
}

TEST_F(SessionFlowTest, ReplacedSessionHasNoProgressToSaveOrRestore) {
  const auto replaced = service().startSession(GAME_HASH, false);
  startGame();
  const auto progress = session().saveState();
  ASSERT_FALSE(progress.empty());

  EXPECT_TRUE(replaced->saveState().empty());
  EXPECT_FALSE(replaced->restoreState(progress));
}

TEST_F(SessionFlowTest, LoadCutOffByEndingTheSessionDoesNotReachTheNextOne) {
  server.holdRequests();
  beginGame(UNKNOWN_HASH);
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));

  endGame();
  server.releaseRequests();
  startGame();

  EXPECT_EQ(session().getLoadResult(), LoadResult::Loaded);
  EXPECT_FALSE(events.has<GameLoadFailedEvent>());
}

TEST_F(SessionFlowTest, LoadCutOffByTheNextSessionDoesNotReachIt) {
  server.holdRequests();
  beginGame(UNKNOWN_HASH);
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));

  beginGame(GAME_HASH);
  server.releaseRequests();

  ASSERT_TRUE(framesUntil([this] { return session().getLoadResult().has_value(); }));
  EXPECT_EQ(session().getLoadResult(), LoadResult::Loaded);
  EXPECT_FALSE(events.has<GameLoadFailedEvent>());
}

TEST_F(SessionFlowTest, EndingASessionWhileARequestIsStuckReturnsAtOnce) {
  server.holdRequests();
  beginGame();
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::AchievementSets));

  const auto start = std::chrono::steady_clock::now();
  endGame();

  EXPECT_LT(std::chrono::steady_clock::now() - start, std::chrono::milliseconds(500));
}

TEST_F(SessionFlowTest, UnlockPublishesTheAchievement) {
  startGame();

  unlock(SECOND_CORE);

  const auto unlocked = events.last<AchievementUnlockedEvent>();
  ASSERT_TRUE(unlocked.has_value());
  EXPECT_EQ(unlocked->achievement.id, SECOND_CORE);
  EXPECT_EQ(unlocked->achievement.title, "Achievement 2");
  EXPECT_EQ(unlocked->achievement.points, 10u);
  EXPECT_FALSE(unlocked->achievement.badgeUrl.empty());
  EXPECT_FALSE(unlocked->hardcore);
}

TEST_F(SessionFlowTest, UnlockIsSentToTheServer) {
  startGame();

  unlock(SECOND_CORE);

  ASSERT_TRUE(server.waitForAwards(1));
  const auto award = server.awards().at(0);
  EXPECT_EQ(award.achievementId, SECOND_CORE);
  EXPECT_FALSE(award.hardcore);
  EXPECT_EQ(award.hash, GAME_HASH);
}

TEST_F(SessionFlowTest, HardcoreUnlockIsSentAsHardcore) {
  startGame(GAME_HASH, true);

  unlock(SECOND_CORE);

  EXPECT_TRUE(events.last<AchievementUnlockedEvent>()->hardcore);
  ASSERT_TRUE(server.waitForAwards(1));
  EXPECT_TRUE(server.awards().at(0).hardcore);
}

TEST_F(SessionFlowTest, EachUnlockIsSentOnce) {
  startGame();

  unlock(FIRST_CORE);
  unlock(SECOND_CORE);
  for (int i = 0; i < 10; ++i) {
    frame();
  }

  ASSERT_TRUE(server.waitForAwards(2));
  EXPECT_FALSE(server.waitForAwards(3, std::chrono::milliseconds(200)));
}

TEST_F(SessionFlowTest, AchievementUnlockedOnTheServerDoesNotUnlockAgain) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  startGame();

  unlock(FIRST_CORE);

  EXPECT_FALSE(events.has<AchievementUnlockedEvent>());
  EXPECT_TRUE(server.awards().empty());
}

TEST_F(SessionFlowTest, SigningOutFromAScoresChangeFinishes) {
  startGame();
  const auto signOut = EventDispatcher::instance().subscribe<ScoresChangedEvent>(
      [this](const ScoresChangedEvent &) { account().signOut(); });

  unlock(THIRD_CORE);

  finishWithin(
      [this] {
        while (!events.has<SignedOutEvent>()) {
          std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
      },
      "Signing out from a scores change");
  EXPECT_FALSE(account().user().has_value());
}

TEST_F(SessionFlowTest, UnlockedAchievementKnowsItsSet) {
  startGame();

  unlock(BONUS);

  EXPECT_EQ(events.last<AchievementUnlockedEvent>()->achievement.setId, BONUS_SET);
}

TEST_F(SessionFlowTest, HardcoreUnlockRaisesTheScore) {
  startGame(GAME_HASH, true);

  unlock(THIRD_CORE);

  EXPECT_TRUE(waitUntil([this] { return account().user()->score == SCORE + server.pointsOf(THIRD_CORE); }));
  EXPECT_EQ(account().user()->casualScore, SOFTCORE_SCORE);
}

TEST_F(SessionFlowTest, CasualUnlockRaisesTheCasualScore) {
  startGame();

  unlock(THIRD_CORE);

  EXPECT_TRUE(
      waitUntil([this] { return account().user()->casualScore == SOFTCORE_SCORE + server.pointsOf(THIRD_CORE); }));
  EXPECT_EQ(account().user()->score, SCORE);
}

TEST_F(SessionFlowTest, UnlockPublishesTheNewScores) {
  startGame();

  unlock(THIRD_CORE);

  ASSERT_TRUE(events.waitFor<ScoresChangedEvent>());
  EXPECT_EQ(events.last<ScoresChangedEvent>()->casualScore, SOFTCORE_SCORE + server.pointsOf(THIRD_CORE));
  EXPECT_EQ(events.last<ScoresChangedEvent>()->score, SCORE);
}

TEST_F(SessionFlowTest, LoadedGameCountsANewUnlock) {
  startGame();

  unlock(SECOND_CORE);

  const auto core = session().getLoadedGame()->sets.at(0);
  EXPECT_EQ(core.numEarned, 1u);
  EXPECT_EQ(core.pointsEarned, 10u);
}

TEST_F(SessionFlowTest, CompletingTheCoreSetPublishesGameCompleted) {
  startGame(GAME_HASH, true);

  unlock(FIRST_CORE);
  unlock(SECOND_CORE);
  unlock(THIRD_CORE);

  ASSERT_TRUE(framesUntil([this] { return events.has<GameCompletedEvent>(); }));
  const auto completed = events.last<GameCompletedEvent>();
  EXPECT_TRUE(completed->hardcore);
  EXPECT_EQ(completed->game.gameId, GAME_ID);
  EXPECT_EQ(completed->game.sets.at(0).numEarnedHardcore, 3u);
  EXPECT_FALSE(events.has<SetCompletedEvent>());
}

TEST_F(SessionFlowTest, CompletingTheBonusSetPublishesSetCompleted) {
  startGame();

  unlock(BONUS);

  ASSERT_TRUE(framesUntil([this] { return events.has<SetCompletedEvent>(); }));
  const auto completed = events.last<SetCompletedEvent>();
  EXPECT_EQ(completed->set.setId, BONUS_SET);
  EXPECT_EQ(completed->set.numEarned, completed->set.numAchievements);
  EXPECT_FALSE(completed->hardcore);
  EXPECT_FALSE(events.has<GameCompletedEvent>());
}

TEST_F(SessionFlowTest, GameIsNotCompletedWhileACoreAchievementIsLocked) {
  startGame();

  unlock(FIRST_CORE);
  unlock(SECOND_CORE);
  ASSERT_TRUE(server.waitForAwards(2));

  EXPECT_FALSE(framesUntil([this] { return events.has<GameCompletedEvent>(); }, std::chrono::milliseconds(200)));
}

TEST_F(SessionFlowTest, MeasuredAchievementShowsItsProgress) {
  const std::string hash = "66666666666666666666666666666666";
  server.addGame(4600, "Collectathon")
      .set(4601, SetType::Core)
      .achievement({.id = 4610, .points = 10, .memAddr = "M:0xH0300=10"})
      .hash(hash);
  startGame(hash);

  memory.set(0x300, 3);
  frame();

  const auto shown = events.last<ProgressShownEvent>();
  ASSERT_TRUE(shown.has_value());
  EXPECT_EQ(shown->achievement.id, 4610u);
  EXPECT_EQ(shown->progress.value, 3u);
  EXPECT_EQ(shown->progress.target, 10u);
}

TEST_F(SessionFlowTest, ProgressIsHiddenWhilePaused) {
  useShortIdleInterval();
  const std::string hash = "66666666666666666666666666666666";
  server.addGame(4600, "Collectathon")
      .set(4601, SetType::Core)
      .achievement({.id = 4610, .points = 10, .memAddr = "M:0xH0300=10"})
      .hash(hash);
  startGame(hash);

  memory.set(0x300, 3);
  frame();
  ASSERT_TRUE(events.has<ProgressShownEvent>());

  EXPECT_TRUE(waitUntil([this] { return events.has<ProgressHiddenEvent>(); }, WAIT * 2));
}

TEST_F(SessionFlowTest, PrimedAchievementShowsAndHidesItsChallenge) {
  startChallengeGame();

  memory.set(0x310, 1);
  frame();
  memory.set(0x310, 0);
  frame();

  ASSERT_TRUE(events.has<ChallengeShownEvent>());
  EXPECT_EQ(events.last<ChallengeShownEvent>()->achievement.id, CHALLENGE);
  ASSERT_TRUE(events.has<ChallengeHiddenEvent>());
  EXPECT_EQ(events.last<ChallengeHiddenEvent>()->achievementId, CHALLENGE);
}

} // namespace firelight::achievements

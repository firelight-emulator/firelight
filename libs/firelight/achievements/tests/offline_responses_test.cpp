#include "repository_test.hpp"

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <offline_responses.hpp>
#include <optional>

namespace firelight::achievements {

namespace {
bool listHas(const nlohmann::json &list, const unsigned achievementId) {
  if (!list.is_array()) {
    return false;
  }
  for (const auto &unlock : list) {
    if (unlock.value("ID", 0u) == achievementId) {
      return true;
    }
  }
  return false;
}

std::optional<int64_t> whenIn(const nlohmann::json &list, const unsigned achievementId) {
  if (!list.is_array()) {
    return std::nullopt;
  }
  for (const auto &unlock : list) {
    if (unlock.value("ID", 0u) == achievementId) {
      return unlock.value("When", int64_t{0});
    }
  }
  return std::nullopt;
}

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}
} // namespace

class BuiltSessionTest : public RepositoryTest {
protected:
  void SetUp() override {
    askAndSave(passwordSignInRequest());
    askAndSave(gameDataRequest());
  }

  nlohmann::json buildSession(const std::string &username = USERNAME) {
    return parseReply(generateStartSessionResponse(sessionRequest(GAME_HASH, username), repository(), repository()));
  }
};

TEST_F(BuiltSessionTest, BuiltSessionSucceeds) {
  askAndSave(sessionRequest());

  EXPECT_EQ(buildSession()["Success"], true);
}

TEST_F(BuiltSessionTest, UnlocksFromTheSavedSessionAreKept) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, SECOND_CORE, false);
  askAndSave(sessionRequest());

  auto session = buildSession();

  EXPECT_TRUE(listHas(session["HardcoreUnlocks"], FIRST_CORE));
  EXPECT_TRUE(listHas(session["Unlocks"], SECOND_CORE));
}

TEST_F(BuiltSessionTest, UnlocksFromTheSavedSessionKeepTheirTimes) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  auto saved = parseReply(askAndSave(sessionRequest()));

  auto session = buildSession();

  ASSERT_TRUE(whenIn(session["Unlocks"], FIRST_CORE).has_value());
  EXPECT_EQ(whenIn(session["Unlocks"], FIRST_CORE), whenIn(saved["Unlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, LoggedCasualUnlockIsAdded) {
  askAndSave(sessionRequest());

  logUnlock(awardRequest(THIRD_CORE, false));

  EXPECT_TRUE(listHas(buildSession()["Unlocks"], THIRD_CORE));
}

TEST_F(BuiltSessionTest, LoggedHardcoreUnlockIsAddedAsHardcore) {
  askAndSave(sessionRequest());

  logUnlock(awardRequest(THIRD_CORE, true));

  EXPECT_TRUE(listHas(buildSession()["HardcoreUnlocks"], THIRD_CORE));
}

TEST_F(BuiltSessionTest, LoggedHardcoreUnlockOfASavedCasualOneBecomesHardcore) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  askAndSave(sessionRequest());

  logUnlock(awardRequest(FIRST_CORE, true));

  auto session = buildSession();
  EXPECT_TRUE(listHas(session["HardcoreUnlocks"], FIRST_CORE));
  EXPECT_FALSE(listHas(session["Unlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, LoggedUnlockHasTheTimeItWasLogged) {
  askAndSave(sessionRequest());

  logUnlock(awardRequest(THIRD_CORE, false));

  const auto when = whenIn(buildSession()["Unlocks"], THIRD_CORE);
  ASSERT_TRUE(when.has_value());
  EXPECT_LE(std::llabs(*when - unixNow()), 60);
}

TEST_F(BuiltSessionTest, LoggedUnlocksAreAddedWithoutASavedSession) {
  logUnlock(awardRequest(THIRD_CORE, false));

  EXPECT_TRUE(listHas(buildSession()["Unlocks"], THIRD_CORE));
}

TEST_F(BuiltSessionTest, UnlockLoggedFromAnotherHashOfTheGameIsAdded) {
  askAndSave(sessionRequest());

  logUnlock(awardRequest(FIRST_CORE, false, OTHER_HASH));

  EXPECT_TRUE(listHas(buildSession()["Unlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, UnlockSentAfterTheSessionWasSavedIsAdded) {
  askAndSave(sessionRequest());
  sendUnlock(awardRequest(FIRST_CORE, true));

  EXPECT_TRUE(listHas(buildSession()["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, UnlockSentAfterARestartIsNewerThanTheSessionSavedBeforeIt) {
  askAndSave(sessionRequest());
  reopen();

  sendUnlock(awardRequest(FIRST_CORE, true));

  EXPECT_TRUE(listHas(buildSession()["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, SessionSavedAfterARestartIsNewerThanTheUnlocksSentBeforeIt) {
  server.allowHardcore(false);
  sendUnlock(awardRequest(FIRST_CORE, true));
  sendUnlock(awardRequest(SECOND_CORE, true));
  reopen();

  askAndSave(sessionRequest());

  EXPECT_FALSE(listHas(buildSession()["HardcoreUnlocks"], SECOND_CORE));
}

TEST_F(BuiltSessionTest, HardcoreUnlockTheServerKeptAsCasualIsCasual) {
  server.allowHardcore(false);
  sendUnlock(awardRequest(FIRST_CORE, true));
  askAndSave(sessionRequest());

  auto session = buildSession();

  EXPECT_TRUE(listHas(session["Unlocks"], FIRST_CORE));
  EXPECT_FALSE(listHas(session["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, UnlockResetOnTheServerIsLeftOut) {
  sendUnlock(awardRequest(FIRST_CORE, false));
  server.resetUnlock(USERNAME, FIRST_CORE);
  askAndSave(sessionRequest());

  auto session = buildSession();

  EXPECT_FALSE(listHas(session["Unlocks"], FIRST_CORE));
  EXPECT_FALSE(listHas(session["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, UnlockResetBeforeAnotherHashWasLoadedIsLeftOut) {
  GameBuilder(server, GAME_ID).hash(OTHER_HASH, {CORE_SET});
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  askAndSave(sessionRequest());

  server.resetUnlock(USERNAME, FIRST_CORE);
  askAndSave(gameDataRequest(OTHER_HASH));
  askAndSave(sessionRequest(OTHER_HASH));

  EXPECT_FALSE(listHas(buildSession()["Unlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, UnlockTheServerSentForAnotherHashIsAdded) {
  GameBuilder(server, GAME_ID).hash(OTHER_HASH, {CORE_SET});
  askAndSave(sessionRequest());

  server.giveUnlock(USERNAME, FIRST_CORE, true);
  askAndSave(gameDataRequest(OTHER_HASH));
  askAndSave(sessionRequest(OTHER_HASH));

  EXPECT_TRUE(listHas(buildSession()["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, SetTheOtherHashDoesNotHaveKeepsItsUnlocks) {
  GameBuilder(server, GAME_ID).hash(OTHER_HASH, {CORE_SET});
  server.giveUnlock(USERNAME, BONUS, false);
  askAndSave(sessionRequest());

  askAndSave(gameDataRequest(OTHER_HASH));
  askAndSave(sessionRequest(OTHER_HASH));

  EXPECT_TRUE(listHas(buildSession()["Unlocks"], BONUS));
}

TEST_F(BuiltSessionTest, UnlockLoggedBeforeAnotherHashsSessionIsNotAddedAgain) {
  GameBuilder(server, GAME_ID).hash(OTHER_HASH, {CORE_SET});
  askAndSave(sessionRequest());
  sendUnlock(awardRequest(FIRST_CORE, false));

  server.resetUnlock(USERNAME, FIRST_CORE);
  askAndSave(gameDataRequest(OTHER_HASH));
  askAndSave(sessionRequest(OTHER_HASH));

  EXPECT_FALSE(listHas(buildSession()["Unlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, RefusedUnlockIsLeftOut) {
  askAndSave(sessionRequest());
  server.respondTo(ServerCall::AwardAchievement, {200, R"({"Success":false,"Error":"Achievement is not active"})"});
  sendUnlock(awardRequest(FIRST_CORE, false));

  logUnlock(awardRequest(SECOND_CORE, false));

  auto session = buildSession();
  ASSERT_TRUE(listHas(session["Unlocks"], SECOND_CORE));
  EXPECT_FALSE(listHas(session["Unlocks"], FIRST_CORE));
  EXPECT_FALSE(listHas(session["HardcoreUnlocks"], FIRST_CORE));
}

TEST_F(BuiltSessionTest, AnotherUsersUnlocksAreLeftOut) {
  askAndSave(sessionRequest());

  logUnlock(awardRequest(FIRST_CORE, false, GAME_HASH, SOMEONE_ELSE));
  logUnlock(awardRequest(SECOND_CORE, false));

  auto session = buildSession();
  ASSERT_TRUE(listHas(session["Unlocks"], SECOND_CORE));
  EXPECT_FALSE(listHas(session["Unlocks"], FIRST_CORE));
}

class BuiltUnlockReplyTest : public RepositoryTest {
protected:
  void SetUp() override {
    askAndSave(passwordSignInRequest());
    askAndSave(gameDataRequest());
    askAndSave(sessionRequest());
  }

  nlohmann::json unlockOffline(const unsigned achievementId, const bool hardcore) {
    const auto award = awardRequest(achievementId, hardcore);
    logUnlock(award);
    return parseReply(generateAwardAchievementResponse(award, repository(), repository()));
  }
};

TEST_F(BuiltUnlockReplyTest, RemainingCountsAHardcoreUnlockTheServerKeptAsCasual) {
  server.allowHardcore(false);
  sendUnlock(awardRequest(FIRST_CORE, true));
  askAndSave(sessionRequest());
  server.allowHardcore(true);

  const auto offline = unlockOffline(SECOND_CORE, true);

  EXPECT_EQ(offline["AchievementsRemaining"],
            parseReply(ask(awardRequest(SECOND_CORE, true)))["AchievementsRemaining"]);
}

TEST_F(BuiltUnlockReplyTest, RemainingLeavesOutTheServersWarningAchievement) {
  server.allowHardcore(false);
  askAndSave(gameDataRequest());
  askAndSave(sessionRequest());
  server.allowHardcore(true);

  const auto offline = unlockOffline(FIRST_CORE, true);

  EXPECT_EQ(offline["AchievementsRemaining"], parseReply(ask(awardRequest(FIRST_CORE, true)))["AchievementsRemaining"]);
}

TEST_F(BuiltUnlockReplyTest, ReplyIsASuccess) { EXPECT_EQ(unlockOffline(FIRST_CORE, false)["Success"], true); }

TEST_F(BuiltUnlockReplyTest, ReplyNamesTheAchievement) {
  EXPECT_EQ(unlockOffline(SECOND_CORE, false)["AchievementID"], SECOND_CORE);
}

TEST_F(BuiltUnlockReplyTest, RemainingCountsTheRestOfItsSet) {
  EXPECT_EQ(unlockOffline(FIRST_CORE, false)["AchievementsRemaining"], 2);
}

TEST_F(BuiltUnlockReplyTest, LastBonusAchievementLeavesNoneRemaining) {
  EXPECT_EQ(unlockOffline(BONUS, false)["AchievementsRemaining"], 0);
}

TEST_F(BuiltUnlockReplyTest, RemainingCountsUnlocksTheServerHad) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  askAndSave(sessionRequest());

  EXPECT_EQ(unlockOffline(SECOND_CORE, false)["AchievementsRemaining"], 1);
}

TEST_F(BuiltUnlockReplyTest, RemainingCountsEarlierOfflineUnlocks) {
  unlockOffline(FIRST_CORE, false);

  EXPECT_EQ(unlockOffline(SECOND_CORE, false)["AchievementsRemaining"], 1);
}

TEST_F(BuiltUnlockReplyTest, RemainingCountsThisUnlockBeforeItIsLogged) {
  const auto reply = generateAwardAchievementResponse(awardRequest(FIRST_CORE, false), repository(), repository());

  EXPECT_EQ(parseReply(reply)["AchievementsRemaining"], 2);
}

TEST_F(BuiltUnlockReplyTest, RemainingIsLeftOutWhenTheGameIsUnknown) {
  const auto award = awardRequest(FIRST_CORE, false, OTHER_HASH);
  logUnlock(award);

  const auto reply = parseReply(generateAwardAchievementResponse(award, repository(), repository()));

  ASSERT_EQ(reply["Success"], true);
  EXPECT_FALSE(reply.contains("AchievementsRemaining"));
}

TEST_F(BuiltUnlockReplyTest, HardcoreRemainingIgnoresCasualUnlocks) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  server.giveUnlock(USERNAME, SECOND_CORE, false);
  askAndSave(sessionRequest());

  EXPECT_EQ(unlockOffline(THIRD_CORE, true)["AchievementsRemaining"], 2);
}

TEST_F(BuiltUnlockReplyTest, CasualRemainingCountsHardcoreUnlocks) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, SECOND_CORE, true);
  askAndSave(sessionRequest());

  EXPECT_EQ(unlockOffline(THIRD_CORE, false)["AchievementsRemaining"], 0);
}

TEST_F(BuiltUnlockReplyTest, HardcoreUnlockRaisesTheScore) {
  auto reply = unlockOffline(THIRD_CORE, true);

  EXPECT_EQ(reply["Score"], SCORE + server.pointsOf(THIRD_CORE));
  EXPECT_EQ(reply["SoftcoreScore"], SOFTCORE_SCORE);
}

TEST_F(BuiltUnlockReplyTest, CasualUnlockRaisesTheCasualScore) {
  auto reply = unlockOffline(THIRD_CORE, false);

  EXPECT_EQ(reply["Score"], SCORE);
  EXPECT_EQ(reply["SoftcoreScore"], SOFTCORE_SCORE + server.pointsOf(THIRD_CORE));
}

TEST_F(BuiltUnlockReplyTest, ScoreIncludesEarlierOfflineUnlocks) {
  unlockOffline(FIRST_CORE, true);

  EXPECT_EQ(unlockOffline(SECOND_CORE, true)["Score"],
            SCORE + server.pointsOf(FIRST_CORE) + server.pointsOf(SECOND_CORE));
}

} // namespace firelight::achievements

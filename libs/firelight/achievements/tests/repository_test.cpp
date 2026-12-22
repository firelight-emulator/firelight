#include "repository_test.hpp"

#include <rc_api_request.h>
#include <set>
#include <thread>
#include <vector>

namespace firelight::achievements {

TEST_F(RepositoryTest, CreatesTheDatabaseFile) {
  repository();

  EXPECT_TRUE(std::filesystem::exists(databasePath()));
}

TEST_F(RepositoryTest, UsesWriteAheadLogging) {
  repository();

  SQLite::Database other(databasePath().string(), SQLite::OPEN_READWRITE);
  EXPECT_EQ(other.execAndGet("PRAGMA journal_mode").getString(), "wal");
}

TEST_F(RepositoryTest, OpensAnExistingDatabase) {
  repository();

  reopen();

  EXPECT_FALSE(repository().getResponse(gameDataRequest()).has_value());
}

TEST_F(RepositoryTest, NothingSavedMeansNoGameData) {
  EXPECT_FALSE(repository().getResponse(gameDataRequest()).has_value());
}

TEST_F(RepositoryTest, SavedGameDataIsReturnedAsReceived) {
  const auto reply = askAndSave(gameDataRequest());

  const auto saved = repository().getResponse(gameDataRequest());

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->status, reply.status);
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, GameDataIsKeptPerHash) {
  const auto game = askAndSave(gameDataRequest(GAME_HASH));
  const auto empty = askAndSave(gameDataRequest(EMPTY_GAME_HASH));

  const auto savedGame = repository().getResponse(gameDataRequest(GAME_HASH));
  const auto savedEmpty = repository().getResponse(gameDataRequest(EMPTY_GAME_HASH));

  ASSERT_TRUE(savedGame.has_value());
  ASSERT_TRUE(savedEmpty.has_value());
  EXPECT_EQ(savedGame->body, game.body);
  EXPECT_EQ(savedEmpty->body, empty.body);
  EXPECT_FALSE(repository().getResponse(gameDataRequest(OTHER_HASH)).has_value());
}

TEST_F(RepositoryTest, NewerGameDataReplacesTheOlder) {
  const auto older = ask(gameDataRequest());
  auto changed = parseReply(older);
  changed["Title"] = "Test Quest: Revised";
  const HttpResponse newer{200, changed.dump()};

  repository().saveResponse(gameDataRequest(), older);
  repository().saveResponse(gameDataRequest(), newer);

  const auto saved = repository().getResponse(gameDataRequest());
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, newer.body);
}

TEST_F(RepositoryTest, UnknownGameAnswerIsSavedToo) {
  const auto reply = askAndSave(gameDataRequest(UNKNOWN_HASH));
  ASSERT_EQ(reply.status, 404);

  const auto saved = repository().getResponse(gameDataRequest(UNKNOWN_HASH));

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->status, 404);
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, SavedGameDataIsFoundAfterTheTokenRenews) {
  const auto reply = askAndSave(gameDataRequest());

  const auto saved = repository().getResponse(gameDataRequest(GAME_HASH, USERNAME, "a-renewed-token"));

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, SavedGameDataIsFoundForAnyUser) {
  const auto reply = askAndSave(gameDataRequest());

  const auto saved = repository().getResponse(gameDataRequest(GAME_HASH, SOMEONE_ELSE));

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, RefusedGameDataRequestKeepsTheSavedGameData) {
  const auto reply = askAndSave(gameDataRequest());
  server.expireToken(USERNAME);

  ASSERT_EQ(askAndSave(gameDataRequest()).status, 401);

  const auto saved = repository().getResponse(gameDataRequest());
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, SavedGameDataSurvivesReopening) {
  const auto reply = askAndSave(gameDataRequest());

  reopen();

  const auto saved = repository().getResponse(gameDataRequest());
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, SavedSessionIsFoundAfterTheTokenRenews) {
  const auto reply = askAndSave(sessionRequest());

  const auto saved = repository().getResponse(sessionRequest(GAME_HASH, USERNAME, "a-renewed-token"));

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->body, reply.body);
}

TEST_F(RepositoryTest, SessionIsKeptPerUserAndHash) {
  askAndSave(sessionRequest(GAME_HASH, USERNAME));

  ASSERT_TRUE(repository().getResponse(sessionRequest(GAME_HASH, USERNAME)).has_value());
  EXPECT_FALSE(repository().getResponse(sessionRequest(GAME_HASH, SOMEONE_ELSE)).has_value());
  EXPECT_FALSE(repository().getResponse(sessionRequest(EMPTY_GAME_HASH, USERNAME)).has_value());
}

TEST_F(RepositoryTest, NothingSavedMeansOfflineSignInFails) { EXPECT_FALSE(succeeded(offlineSignIn())); }

TEST_F(RepositoryTest, SignInIsReplayedWithTheGivenToken) {
  askAndSave(passwordSignInRequest());

  const auto reply = offlineSignIn();

  ASSERT_TRUE(succeeded(reply));
  auto body = parseReply(reply);
  EXPECT_EQ(body["User"], USERNAME);
  EXPECT_EQ(body["Token"], STORED_TOKEN);
  EXPECT_EQ(body["Score"], SCORE);
  EXPECT_EQ(body["SoftcoreScore"], SOFTCORE_SCORE);
}

TEST_F(RepositoryTest, TokenSignInIsReplayedToo) {
  askAndSave(tokenSignInRequest());

  const auto reply = offlineSignIn();

  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["User"], USERNAME);
}

TEST_F(RepositoryTest, SignInTypedInAnotherCaseIsReplayed) {
  askAndSave(passwordSignInRequest("player"));

  const auto reply = offlineSignIn(USERNAME);

  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["User"], USERNAME);
}

TEST_F(RepositoryTest, SignInIsKeptPerUser) {
  askAndSave(passwordSignInRequest());

  ASSERT_TRUE(succeeded(offlineSignIn(USERNAME)));
  EXPECT_FALSE(succeeded(offlineSignIn(SOMEONE_ELSE)));
}

TEST_F(RepositoryTest, FailedSignInKeepsTheSavedOne) {
  askAndSave(passwordSignInRequest());

  ASSERT_EQ(askAndSave(passwordSignInRequest(USERNAME, "not-the-password")).status, 401);

  const auto reply = offlineSignIn();
  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["Score"], SCORE);
}

TEST_F(RepositoryTest, SavedSignInSurvivesReopening) {
  askAndSave(passwordSignInRequest());

  reopen();

  EXPECT_TRUE(succeeded(offlineSignIn()));
}

TEST_F(RepositoryTest, SavedSignInDoesNotKeepTheToken) {
  askAndSave(passwordSignInRequest());
  const auto token = server.tokenOf(USERNAME);
  ASSERT_FALSE(token.empty());

  const auto saved = repository().getResponse(passwordSignInRequest());
  ASSERT_TRUE(saved.has_value());
  EXPECT_NE(parseReply(*saved)["Token"], token);

  EXPECT_EQ(databaseBytes().find(token), std::string::npos);
}

TEST_F(RepositoryTest, NothingSavedMeansNoCredentials) { EXPECT_FALSE(repository().loadCredentials().has_value()); }

TEST_F(RepositoryTest, SavedCredentialsAreReturned) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});

  const auto saved = repository().loadCredentials();

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, USERNAME);
  EXPECT_EQ(saved->token, STORED_TOKEN);
}

TEST_F(RepositoryTest, RenewedTokenReplacesTheOlder) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  repository().saveCredentials({.username = USERNAME, .token = "a-renewed-token"});

  const auto saved = repository().loadCredentials();

  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, USERNAME);
  EXPECT_EQ(saved->token, "a-renewed-token");
}

TEST_F(RepositoryTest, SomeoneElsesCredentialsReplaceTheFirstUsers) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  repository().saveCredentials({.username = SOMEONE_ELSE, .token = "someone-elses-token"});

  const auto saved = repository().loadCredentials();
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, SOMEONE_ELSE);
  EXPECT_EQ(saved->token, "someone-elses-token");

  repository().clearCredentials();
  EXPECT_FALSE(repository().loadCredentials().has_value());
}

TEST_F(RepositoryTest, SavedCredentialsSurviveReopening) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});

  reopen();

  const auto saved = repository().loadCredentials();
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, USERNAME);
  EXPECT_EQ(saved->token, STORED_TOKEN);
}

TEST_F(RepositoryTest, ClearedCredentialsStayGoneAfterReopening) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  ASSERT_TRUE(repository().loadCredentials().has_value());

  repository().clearCredentials();
  EXPECT_FALSE(repository().loadCredentials().has_value());

  reopen();
  EXPECT_FALSE(repository().loadCredentials().has_value());
}

TEST_F(RepositoryTest, ClearingWithNothingSavedStillLetsCredentialsBeSaved) {
  repository().clearCredentials();
  EXPECT_FALSE(repository().loadCredentials().has_value());

  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  EXPECT_TRUE(repository().loadCredentials().has_value());
}

TEST_F(RepositoryTest, ClearingCredentialsKeepsTheUnsentUnlocks) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());

  repository().clearCredentials();

  ASSERT_FALSE(repository().loadCredentials().has_value());
  EXPECT_EQ(repository().unsentOf(USERNAME).size(), 1);
}

TEST_F(RepositoryTest, ClearedTokenIsNotLeftInTheFile) {
  repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN});
  ASSERT_NE(databaseBytes().find(STORED_TOKEN), std::string::npos);

  repository().clearCredentials();

  EXPECT_EQ(databaseBytes().find(STORED_TOKEN), std::string::npos);
}

TEST_F(RepositoryTest, DefaultCredentialStoreSharesTheDatabase) {
  const auto store = createDefaultCredentialStore(databasePath().string());

  store->saveCredentials({.username = USERNAME, .token = STORED_TOKEN});

  const auto saved = repository().loadCredentials();
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, USERNAME);
  EXPECT_EQ(saved->token, STORED_TOKEN);
}

TEST_F(RepositoryTest, SignInSavedBeforeTheServiceStartsIsUsed) {
  EventRecorder events;
  const auto store = createDefaultCredentialStore(databasePath().string());
  store->saveCredentials({.username = USERNAME, .token = server.tokenOf(USERNAME)});

  const auto service = createAchievementService(
      {.databasePath = databasePath().string(), .httpClient = server, .credentialStore = *store});

  ASSERT_TRUE(events.waitFor<SignedInEvent>());
  EXPECT_EQ(service->getAccount().user()->username, USERNAME);
  service->getAccount().signOut();
  EXPECT_FALSE(store->loadCredentials().has_value());
}

class BusyDatabaseTest : public RepositoryTest {
protected:
  void whileAnotherConnectionWrites(const std::function<void()> &work) {
    repository();
    SQLite::Database other(databasePath().string(), SQLite::OPEN_READWRITE, 5000);
    other.exec("BEGIN IMMEDIATE");

    const std::jthread finish([&other] {
      std::this_thread::sleep_for(std::chrono::milliseconds(100));
      other.exec("COMMIT");
    });
    work();
  }
};

TEST_F(BusyDatabaseTest, UnlockIsStillLogged) {
  whileAnotherConnectionWrites([this] { EXPECT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value()); });

  EXPECT_EQ(repository().unsentOf(USERNAME).size(), 1u);
}

TEST_F(BusyDatabaseTest, AnswerToAnUnlockIsStillSaved) {
  const auto award = awardRequest(FIRST_CORE, true);
  const auto entry = logUnlock(award);
  ASSERT_TRUE(entry.has_value());
  const auto reply = ask(award);

  whileAnotherConnectionWrites([&] { EXPECT_TRUE(repository().recordResult(*entry, reply)); });

  EXPECT_TRUE(repository().unsentOf(USERNAME).empty());
}

TEST_F(BusyDatabaseTest, HardcoreUnlockIsStillDemoted) {
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());

  whileAnotherConnectionWrites([this] { repository().demote(SESSION_ID); });

  EXPECT_EQ(repository().unconfirmedHardcoreIn(SESSION_ID), 0u);
}

TEST_F(BusyDatabaseTest, SignInIsStillSaved) {
  whileAnotherConnectionWrites([this] { repository().saveCredentials({.username = USERNAME, .token = STORED_TOKEN}); });

  EXPECT_TRUE(repository().loadCredentials().has_value());
}

TEST_F(RepositoryTest, UnlockCanBeWrittenToTheLog) {
  EXPECT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());
}

TEST_F(RepositoryTest, ServersAnswerToAnUnlockCanBeRecorded) {
  const auto award = awardRequest(FIRST_CORE, true);
  const auto entry = logUnlock(award);
  ASSERT_TRUE(entry.has_value());

  EXPECT_TRUE(repository().recordResult(*entry, ask(award)));
}

TEST_F(RepositoryTest, UnsentHardcoreUnlockIsAddedToTheScore) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());

  logUnlock(awardRequest(FIRST_CORE, true));

  auto body = parseReply(offlineSignIn());
  EXPECT_EQ(body["Score"], SCORE + server.pointsOf(FIRST_CORE));
  EXPECT_EQ(body["SoftcoreScore"], SOFTCORE_SCORE);
}

TEST_F(RepositoryTest, UnsentCasualUnlockIsAddedToTheCasualScore) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());

  logUnlock(awardRequest(FIRST_CORE, false));

  auto body = parseReply(offlineSignIn());
  EXPECT_EQ(body["Score"], SCORE);
  EXPECT_EQ(body["SoftcoreScore"], SOFTCORE_SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, NothingSavedMeansNoScores) { EXPECT_FALSE(repository().scoresOf(USERNAME).has_value()); }

TEST_F(RepositoryTest, ScoresCountTheUnsentUnlocks) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  logUnlock(awardRequest(FIRST_CORE, true));
  logUnlock(awardRequest(SECOND_CORE, false));

  const auto scores = repository().scoresOf(USERNAME);

  ASSERT_TRUE(scores.has_value());
  EXPECT_EQ(scores->hardcore, SCORE + server.pointsOf(FIRST_CORE));
  EXPECT_EQ(scores->softcore, SOFTCORE_SCORE + server.pointsOf(SECOND_CORE));
}

TEST_F(RepositoryTest, UnlockSentAfterSigningInIsCounted) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());

  sendUnlock(awardRequest(FIRST_CORE, true));

  EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, UnlockSentBeforeSigningInIsNotCountedTwice) {
  askAndSave(gameDataRequest());
  sendUnlock(awardRequest(FIRST_CORE, true));

  askAndSave(passwordSignInRequest());

  EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, RefusedUnlockIsNotCounted) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  server.respondTo(ServerCall::AwardAchievement, {200, R"({"Success":false,"Error":"Achievement is not active"})"});

  sendUnlock(awardRequest(FIRST_CORE, true));

  const auto reply = offlineSignIn();
  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["Score"], SCORE);
}

TEST_F(RepositoryTest, UnlockTheServerAlreadyHadIsNotCountedAgain) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());

  sendUnlock(awardRequest(FIRST_CORE, true));

  const auto reply = offlineSignIn();
  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["Score"], SCORE);
}

TEST_F(RepositoryTest, OnlyTheSignedInUsersUnlocksAreCounted) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());

  logUnlock(awardRequest(FIRST_CORE, true));
  logUnlock(awardRequest(THIRD_CORE, true, GAME_HASH, SOMEONE_ELSE));

  EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, UnsentUnlockIsStillCountedAfterReopening) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  logUnlock(awardRequest(FIRST_CORE, true));

  reopen();

  EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, EachUnlockGetsItsOwnEntry) {
  const auto first = logUnlock(awardRequest(FIRST_CORE, true));
  const auto second = logUnlock(awardRequest(SECOND_CORE, true));

  ASSERT_TRUE(first.has_value());
  ASSERT_TRUE(second.has_value());
  EXPECT_NE(*first, *second);
}

TEST_F(RepositoryTest, RetriedUnlockLandsOnTheSameEntry) {
  const auto award = awardRequest(FIRST_CORE, true);
  auto retry = award;
  retry.body += "&o=3";

  const auto first = logUnlock(award);
  const auto again = logUnlock(retry);

  ASSERT_TRUE(first.has_value());
  EXPECT_EQ(again, first);
}

TEST_F(RepositoryTest, SameUnlockInAnotherSessionGetsItsOwnEntry) {
  const auto first = logUnlock(awardRequest(FIRST_CORE, true), 1);
  const auto second = logUnlock(awardRequest(FIRST_CORE, true), 2);

  ASSERT_TRUE(first.has_value());
  ASSERT_TRUE(second.has_value());
  EXPECT_NE(*first, *second);
}

TEST_F(RepositoryTest, RequestThatIsNotAnUnlockIsNotLogged) { EXPECT_FALSE(logUnlock(gameDataRequest()).has_value()); }

TEST_F(RepositoryTest, UnlockWithoutAnAchievementIsNotLogged) {
  const auto award = request(RequestType::AwardAchievement, "awardachievement",
                             {{"u", USERNAME}, {"t", server.tokenOf(USERNAME)}, {"h", "1"}, {"m", GAME_HASH}});

  EXPECT_FALSE(logUnlock(award).has_value());
}

TEST_F(RepositoryTest, UnlocksLoggedFromTwoThreadsGetTheirOwnEntries) {
  constexpr int PER_THREAD = 300;
  std::vector<int64_t> hardcoreEntries;
  std::vector<int64_t> casualEntries;
  repository();

  const auto logMany = [this](const bool hardcore, std::vector<int64_t> &entries) {
    for (int session = 1; session <= PER_THREAD; ++session) {
      if (const auto entry = logUnlock(awardRequest(FIRST_CORE, hardcore), session)) {
        entries.push_back(*entry);
      }
    }
  };
  std::thread hardcoreThread(logMany, true, std::ref(hardcoreEntries));
  std::thread casualThread(logMany, false, std::ref(casualEntries));
  hardcoreThread.join();
  casualThread.join();

  std::set<int64_t> distinct(hardcoreEntries.begin(), hardcoreEntries.end());
  distinct.insert(casualEntries.begin(), casualEntries.end());
  EXPECT_EQ(hardcoreEntries.size(), static_cast<size_t>(PER_THREAD));
  EXPECT_EQ(casualEntries.size(), static_cast<size_t>(PER_THREAD));
  EXPECT_EQ(distinct.size(), static_cast<size_t>(2 * PER_THREAD));
}

TEST_F(RepositoryTest, ResultForAnUnknownEntryIsIgnored) {
  EXPECT_FALSE(repository().recordResult(12345, {200, R"({"Success":true,"Score":1,"SoftcoreScore":1})"}));
}

TEST_F(RepositoryTest, UnlockOnAConsoleTheServerNoLongerSupportsIsSettled) {
  const auto entry = logUnlock(awardRequest(FIRST_CORE, true));
  ASSERT_TRUE(entry.has_value());

  EXPECT_TRUE(
      repository().recordResult(*entry, {403, R"({"Success":false,"Status":403,"Code":"unsupported_system",)"
                                              R"("Error":"Cannot unlock achievements for unsupported console."})"}));
}

TEST_F(RepositoryTest, RefusedUnlockIsSettled) {
  const auto entry = logUnlock(awardRequest(FIRST_CORE, true));
  ASSERT_TRUE(entry.has_value());

  EXPECT_TRUE(repository().recordResult(*entry, {200, R"({"Success":false,"Error":"Achievement is not active"})"}));
}

class UnsettledUnlockTest : public RepositoryTest {
protected:
  void SetUp() override {
    askAndSave(passwordSignInRequest());
    askAndSave(gameDataRequest());
  }

  bool answerWith(const HttpResponse &reply) {
    const auto entry = logUnlock(awardRequest(FIRST_CORE, true));
    EXPECT_TRUE(entry.has_value());
    return entry && repository().recordResult(*entry, reply);
  }

  void expectStillUnsent() { EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE)); }
};

TEST_F(UnsettledUnlockTest, ExpiredSignInLeavesItUnsent) {
  server.expireToken(USERNAME);
  const auto reply = ask(awardRequest(FIRST_CORE, true));
  ASSERT_EQ(reply.status, 401);

  EXPECT_FALSE(answerWith(reply));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, BannedAccountLeavesItUnsent) {
  server.ban(USERNAME);
  const auto reply = ask(awardRequest(FIRST_CORE, true));
  ASSERT_EQ(reply.status, 403);

  EXPECT_FALSE(answerWith(reply));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, BlockedClientLeavesItUnsent) {
  EXPECT_FALSE(answerWith(
      {403, R"({"Success":false,"Status":403,"Code":"unsupported_client","Error":"This client is not supported."})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, UnauthorizedLeavesItUnsentWithoutACode) {
  EXPECT_FALSE(answerWith({401, R"({"Success":false,"Error":"Unauthorized"})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, SignInCodeLeavesItUnsentWhateverTheStatus) {
  EXPECT_FALSE(
      answerWith({200, R"({"Success":false,"Code":"expired_token","Error":"The access token has expired."})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, ServerErrorLeavesItUnsent) {
  EXPECT_FALSE(answerWith({503, R"({"Success":false,"Error":"Down for maintenance"})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, TooManyRequestsLeavesItUnsent) {
  EXPECT_FALSE(answerWith({429, R"({"Success":false,"Error":"Too many requests"})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, ErrorPageLeavesItUnsent) {
  EXPECT_FALSE(answerWith({200, "<html><head><title>Sign in to the network</title></head></html>"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, ReplyWithoutASuccessFlagLeavesItUnsent) {
  EXPECT_FALSE(answerWith({200, R"({"Score":1})"}));
  expectStillUnsent();
}

TEST_F(UnsettledUnlockTest, NoConnectionLeavesItUnsent) {
  EXPECT_FALSE(answerWith({RC_API_SERVER_RESPONSE_RETRYABLE_CLIENT_ERROR, "Could not connect"}));
  expectStillUnsent();
}

TEST_F(RepositoryTest, RetriedUnlockIsCountedOnce) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  auto retry = awardRequest(FIRST_CORE, true);
  retry.body += "&o=3";

  logUnlock(awardRequest(FIRST_CORE, true));
  logUnlock(retry);

  EXPECT_EQ(parseReply(offlineSignIn())["Score"], SCORE + server.pointsOf(FIRST_CORE));
}

TEST_F(RepositoryTest, UnlockFromAGameWithoutSavedDataAddsNothing) {
  askAndSave(passwordSignInRequest());

  logUnlock(awardRequest(FIRST_CORE, true));

  const auto reply = offlineSignIn();
  ASSERT_TRUE(succeeded(reply));
  EXPECT_EQ(parseReply(reply)["Score"], SCORE);
}

TEST_F(RepositoryTest, UnsentUnlocksFromSeveralGamesAreAllCounted) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest(GAME_HASH));

  logUnlock(awardRequest(FIRST_CORE, true, GAME_HASH));
  logUnlock(awardRequest(BONUS, false, GAME_HASH));

  auto body = parseReply(offlineSignIn());
  EXPECT_EQ(body["Score"], SCORE + server.pointsOf(FIRST_CORE));
  EXPECT_EQ(body["SoftcoreScore"], SOFTCORE_SCORE + server.pointsOf(BONUS));
}

// The offline score has to match what the server reports once the unsent unlocks sync

class OfflineScoreTest : public RepositoryTest {
protected:
  void signInAndLoad() {
    askAndSave(passwordSignInRequest());
    askAndSave(gameDataRequest());
    askAndSave(sessionRequest());
  }

  void expectSameAsTheServerAfter(const std::vector<Request> &unsent) {
    const auto offline = parseReply(offlineSignIn());

    nlohmann::json online;
    for (const auto &award : unsent) {
      online = parseReply(ask(award));
    }

    ASSERT_TRUE(online.contains("Score"));
    EXPECT_EQ(offline["Score"], online["Score"]);
    EXPECT_EQ(offline["SoftcoreScore"], online["SoftcoreScore"]);
  }
};

TEST_F(OfflineScoreTest, UnlockInBothModesCountsOnceAsHardcore) {
  signInAndLoad();
  const auto casual = awardRequest(FIRST_CORE, false);
  const auto hardcore = awardRequest(FIRST_CORE, true);

  logUnlock(casual);
  logUnlock(hardcore);

  expectSameAsTheServerAfter({casual, hardcore});
}

TEST_F(OfflineScoreTest, HardcoreUnlockOfOneTheServerKeptAsCasualMovesItsPoints) {
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  server.allowHardcore(false);
  sendUnlock(awardRequest(FIRST_CORE, true));
  askAndSave(sessionRequest());
  server.allowHardcore(true);
  const auto hardcore = awardRequest(FIRST_CORE, true);

  logUnlock(hardcore);

  expectSameAsTheServerAfter({hardcore});
}

TEST_F(OfflineScoreTest, EachUnlockIsComparedWithTheSessionOfItsOwnHash) {
  GameBuilder(server, GAME_ID).hash(OTHER_HASH);
  askAndSave(passwordSignInRequest());
  askAndSave(gameDataRequest());
  askAndSave(gameDataRequest(OTHER_HASH));
  askAndSave(sessionRequest());
  server.allowHardcore(false);
  sendUnlock(awardRequest(FIRST_CORE, true));
  askAndSave(sessionRequest(OTHER_HASH));
  server.allowHardcore(true);
  const auto casual = awardRequest(SECOND_CORE, false);
  const auto hardcore = awardRequest(FIRST_CORE, true, OTHER_HASH);

  logUnlock(casual);
  logUnlock(hardcore);

  expectSameAsTheServerAfter({casual, hardcore});
}

TEST_F(OfflineScoreTest, HardcoreUnlockOfOneTheServerHadInCasualMovesItsPoints) {
  ask(awardRequest(FIRST_CORE, false));
  signInAndLoad();
  const auto hardcore = awardRequest(FIRST_CORE, true);

  logUnlock(hardcore);

  expectSameAsTheServerAfter({hardcore});
}

TEST_F(OfflineScoreTest, HardcoreUnlockOfOneSentInCasualMovesItsPoints) {
  signInAndLoad();
  sendUnlock(awardRequest(FIRST_CORE, false));
  const auto hardcore = awardRequest(FIRST_CORE, true);

  logUnlock(hardcore);

  expectSameAsTheServerAfter({hardcore});
}

TEST_F(OfflineScoreTest, UnlockTheSavedSessionAlreadyHasAddsNothing) {
  ask(awardRequest(FIRST_CORE, true));
  signInAndLoad();
  const auto hardcore = awardRequest(FIRST_CORE, true);

  logUnlock(hardcore);

  expectSameAsTheServerAfter({hardcore});
}

TEST_F(OfflineScoreTest, CasualUnlockOfOneTheServerHadInHardcoreAddsNothing) {
  ask(awardRequest(FIRST_CORE, true));
  signInAndLoad();
  const auto casual = awardRequest(FIRST_CORE, false);

  logUnlock(casual);

  expectSameAsTheServerAfter({casual});
}

TEST_F(OfflineScoreTest, MixOfUnlocksMatchesTheServer) {
  ask(awardRequest(SECOND_CORE, false));
  signInAndLoad();
  sendUnlock(awardRequest(THIRD_CORE, false));
  const std::vector unsent{awardRequest(FIRST_CORE, true), awardRequest(SECOND_CORE, true),
                           awardRequest(THIRD_CORE, true), awardRequest(BONUS, false)};

  for (const auto &award : unsent) {
    logUnlock(award);
  }

  expectSameAsTheServerAfter(unsent);
}

} // namespace firelight::achievements

#include "repository_test.hpp"

#include <SQLiteCpp/Database.h>
#include <SQLiteCpp/Statement.h>
#include <algorithm>
#include <chrono>
#include <format>
#include <map>
#include <nlohmann/json.hpp>
#include <optional>
#include <string>
#include <vector>

namespace firelight::achievements {

namespace {

constexpr unsigned MULTI_GAME_ID = 9000;
constexpr unsigned MULTI_CORE_SET = 9100;
constexpr unsigned SPECIALTY_SET = 9200;
constexpr unsigned MULTI_FIRST = 91;
constexpr unsigned MULTI_SECOND = 92;
constexpr unsigned SPECIALTY = 93;
const std::string BASE_HASH = "33333333333333333333333333333333";
const std::string SPECIALTY_HASH = "44444444444444444444444444444444";

const HttpResponse REFUSED{200, R"({"Success":false,"Error":"Unofficial achievements cannot be unlocked"})"};

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

int64_t unixOf(const std::chrono::system_clock::time_point when) {
  return std::chrono::duration_cast<std::chrono::seconds>(when.time_since_epoch()).count();
}

std::vector<unsigned> idsOf(const std::vector<AchievementInfo> &achievements) {
  std::vector<unsigned> ids;
  for (const auto &achievement : achievements) {
    ids.push_back(achievement.id);
  }
  return ids;
}

std::vector<unsigned> setIdsOf(const GameSummary &game) {
  std::vector<unsigned> ids;
  for (const auto &set : game.sets) {
    ids.push_back(set.setId);
  }
  return ids;
}

} // namespace

class AchievementDataRepositoryTest : public RepositoryTest {
protected:
  using Rows = std::map<std::string, std::vector<std::vector<std::string>>>;

  AchievementDataRepositoryTest() {
    server.addGame(MULTI_GAME_ID, "Multi Quest")
        .set(MULTI_CORE_SET, SetType::Core)
        .achievement(MULTI_FIRST, 5)
        .achievement(MULTI_SECOND, 10)
        .set(SPECIALTY_SET, SetType::Specialty, "Specialty")
        .achievement({.id = SPECIALTY, .points = 20, .type = "progression"})
        .hash(BASE_HASH, {MULTI_CORE_SET})
        .hash(SPECIALTY_HASH, {MULTI_CORE_SET, SPECIALTY_SET});
  }

  void TearDown() override {
    if (checkRebuildAtEnd) {
      expectRebuildToMatch();
    }
  }

  void loadOnline(const std::string &hash = GAME_HASH, const std::string &username = USERNAME) {
    askAndSave(gameDataRequest(hash, username));
    askAndSave(sessionRequest(hash, username));
  }

  void saveGameData(const std::string &hash, const nlohmann::json &reply) {
    repository().saveResponse(gameDataRequest(hash), {200, reply.dump()});
  }

  std::optional<GameSummary> game(const std::string &hash = GAME_HASH, const std::string &username = USERNAME) {
    return repository().getGameSummary(username, hash);
  }

  SetSummary set(const unsigned setId, const std::string &hash = GAME_HASH, const std::string &username = USERNAME) {
    const auto found = game(hash, username);
    if (!found) {
      ADD_FAILURE() << "No game for " << hash;
      return {};
    }
    const auto it = std::ranges::find(found->sets, setId, &SetSummary::setId);
    if (it == found->sets.end()) {
      ADD_FAILURE() << "No set " << setId << " for " << hash;
      return {};
    }
    return *it;
  }

  std::vector<AchievementInfo> list(const unsigned setId = CORE_SET, const std::string &username = USERNAME) {
    return repository().getAchievements(username, setId);
  }

  AchievementInfo achievement(const unsigned id, const unsigned setId = CORE_SET,
                              const std::string &username = USERNAME) {
    const auto all = list(setId, username);
    const auto it = std::ranges::find(all, id, &AchievementInfo::id);
    if (it == all.end()) {
      ADD_FAILURE() << "No achievement " << id << " in set " << setId;
      return {};
    }
    return *it;
  }

  void saveProgress(const unsigned id, const unsigned value, const unsigned target,
                    const std::string &username = USERNAME) {
    repository().saveProgress(username, {{id, Progress{value, target, std::format("{}/{}", value, target)}}});
  }

  std::string shownProgress(const unsigned id, const std::string &username = USERNAME) {
    const auto progress = achievement(id, CORE_SET, username).progress;
    return progress ? progress->text : "nothing";
  }

  int64_t serverUnlockTime(const unsigned achievementId, const std::string &username = USERNAME) const {
    return server.unlocksOf(username).at(achievementId).when;
  }

  Rows screenRows() const {
    SQLite::Database db(databasePath().string(), SQLite::OPEN_READONLY);
    Rows rows;
    for (const auto *table : {"games", "hashes", "hash_sets", "sets", "achievements", "user_unlocks"}) {
      SQLite::Statement query(db, std::string("SELECT * FROM ") + table);
      auto &tableRows = rows[table];
      while (query.executeStep()) {
        auto &row = tableRows.emplace_back();
        for (int i = 0; i < query.getColumnCount(); ++i) {
          const auto column = query.getColumn(i);
          row.push_back(column.isNull() ? "NULL" : column.getString());
        }
      }
      std::ranges::sort(tableRows);
    }
    return rows;
  }

  void changeDatabase(const std::string &sql) {
    closeRepository();
    SQLite::Database db(databasePath().string(), SQLite::OPEN_READWRITE);
    db.exec(sql);
  }

  void backToVersionOne() {
    changeDatabase("DROP TABLE games; DROP TABLE hashes; DROP TABLE sets; DROP TABLE hash_sets; "
                   "DROP TABLE achievements; DROP TABLE user_unlocks; DROP TABLE progress; PRAGMA user_version = 1;");
  }

  void breakDataTables() {
    closeRepository();
    {
      SQLite::Database db(databasePath().string(), SQLite::OPEN_READWRITE);
      db.exec("DROP TABLE user_unlocks");
    }
    repository();
    checkRebuildAtEnd = false;
  }

  void expectRebuildToMatch() {
    const auto refreshed = screenRows();
    backToVersionOne();
    repository();
    EXPECT_EQ(screenRows(), refreshed);
  }

  EventRecorder events;
  bool checkRebuildAtEnd = true;
};

TEST_F(AchievementDataRepositoryTest, GameDataShowsItsGameAndSets) {
  askAndSave(gameDataRequest());

  const auto found = game();

  ASSERT_TRUE(found.has_value());
  EXPECT_EQ(found->gameId, GAME_ID);
  EXPECT_EQ(found->title, GAME_TITLE);
  EXPECT_EQ(found->iconUrl, "https://media.retroachievements.org/Images/001234.png");
  ASSERT_EQ(found->sets.size(), 2u);

  const auto &core = found->sets[0];
  EXPECT_EQ(core.setId, CORE_SET);
  EXPECT_EQ(core.type, SetType::Core);
  EXPECT_EQ(core.title, GAME_TITLE);
  EXPECT_EQ(core.iconUrl, "https://media.retroachievements.org/Images/001111.png");
  EXPECT_EQ(core.numAchievements, 3u);
  EXPECT_EQ(core.points, 40u);
  EXPECT_EQ(core.numEarned, 0u);

  const auto &bonus = found->sets[1];
  EXPECT_EQ(bonus.setId, BONUS_SET);
  EXPECT_EQ(bonus.type, SetType::Bonus);
  EXPECT_EQ(bonus.title, "Bonus");
  EXPECT_EQ(bonus.numAchievements, 1u);
  EXPECT_EQ(bonus.points, 50u);
}

TEST_F(AchievementDataRepositoryTest, HashWithoutSavedGameDataIsUnknown) {
  askAndSave(gameDataRequest());

  EXPECT_FALSE(game(OTHER_HASH).has_value());
}

TEST_F(AchievementDataRepositoryTest, UnknownGameAnswerLeavesTheHashUnknown) {
  askAndSave(gameDataRequest(UNKNOWN_HASH));

  EXPECT_FALSE(game(UNKNOWN_HASH).has_value());
}

TEST_F(AchievementDataRepositoryTest, GameWithNoAchievementsHasAnEmptySet) {
  askAndSave(gameDataRequest(EMPTY_GAME_HASH));

  const auto found = game(EMPTY_GAME_HASH);

  ASSERT_TRUE(found.has_value());
  EXPECT_EQ(found->gameId, EMPTY_GAME_ID);
  ASSERT_EQ(found->sets.size(), 1u);
  EXPECT_EQ(found->sets[0].numAchievements, 0u);
}

TEST_F(AchievementDataRepositoryTest, AchievementsComeInTheServersOrder) {
  askAndSave(gameDataRequest());

  EXPECT_EQ(idsOf(list(CORE_SET)), (std::vector{FIRST_CORE, SECOND_CORE, THIRD_CORE}));
  EXPECT_EQ(idsOf(list(BONUS_SET)), std::vector{BONUS});
}

TEST_F(AchievementDataRepositoryTest, AchievementKeepsTheServersDetails) {
  askAndSave(gameDataRequest());

  const auto found = achievement(SECOND_CORE);

  EXPECT_EQ(found.setId, CORE_SET);
  EXPECT_EQ(found.title, "Achievement 2");
  EXPECT_EQ(found.description, "Description of achievement 2");
  EXPECT_EQ(found.points, 10u);
  EXPECT_EQ(found.type, "standard");
  EXPECT_EQ(found.badgeUrl, "https://media.retroachievements.org/Badge/00002.png");
  EXPECT_EQ(found.badgeLockedUrl, "https://media.retroachievements.org/Badge/00002_lock.png");
  EXPECT_FLOAT_EQ(found.rarity, 50.0f);
  EXPECT_FLOAT_EQ(found.rarityHardcore, 25.0f);
  EXPECT_FALSE(found.earnedAt.has_value());
  EXPECT_FALSE(found.earnedHardcoreAt.has_value());
  EXPECT_FALSE(found.progress.has_value());
}

TEST_F(AchievementDataRepositoryTest, AchievementTypeComesFromTheServer) {
  askAndSave(gameDataRequest(SPECIALTY_HASH));

  const auto found = achievement(SPECIALTY, SPECIALTY_SET);

  EXPECT_EQ(found.type, "progression");
}

TEST_F(AchievementDataRepositoryTest, UnofficialAchievementIsLeftOut) {
  auto reply = parseReply(ask(gameDataRequest()));
  reply["Sets"][0]["Achievements"][1]["Flags"] = 5;

  saveGameData(GAME_HASH, reply);

  EXPECT_EQ(idsOf(list(CORE_SET)), (std::vector{FIRST_CORE, THIRD_CORE}));
  EXPECT_EQ(set(CORE_SET).numAchievements, 2u);
}

TEST_F(AchievementDataRepositoryTest, WarningAchievementIsLeftOut) {
  server.allowHardcore(false);

  loadOnline();

  EXPECT_EQ(idsOf(list(CORE_SET)), (std::vector{FIRST_CORE, SECOND_CORE, THIRD_CORE}));
  const auto core = set(CORE_SET);
  EXPECT_EQ(core.numAchievements, 3u);
  EXPECT_EQ(core.numEarned, 0u);
}

TEST_F(AchievementDataRepositoryTest, NewerGameDataReplacesTheGame) {
  auto reply = parseReply(askAndSave(gameDataRequest()));
  reply["Title"] = "Test Quest: Revised";

  saveGameData(GAME_HASH, reply);

  ASSERT_TRUE(game().has_value());
  EXPECT_EQ(game()->title, "Test Quest: Revised");
}

TEST_F(AchievementDataRepositoryTest, AchievementTheServerRemovedGoesAway) {
  auto reply = parseReply(askAndSave(gameDataRequest()));
  reply["Sets"][0]["Achievements"].erase(2);

  saveGameData(GAME_HASH, reply);

  EXPECT_EQ(idsOf(list(CORE_SET)), (std::vector{FIRST_CORE, SECOND_CORE}));
  EXPECT_EQ(set(CORE_SET).numAchievements, 2u);
}

TEST_F(AchievementDataRepositoryTest, HashMovedToAnotherGameShowsItsNewGame) {
  askAndSave(gameDataRequest(GAME_HASH));

  saveGameData(GAME_HASH, parseReply(ask(gameDataRequest(EMPTY_GAME_HASH))));

  ASSERT_TRUE(game().has_value());
  EXPECT_EQ(game()->gameId, EMPTY_GAME_ID);
  EXPECT_TRUE(list(CORE_SET).empty());
}

TEST_F(AchievementDataRepositoryTest, HashTheServerNoLongerKnowsIsUnknown) {
  askAndSave(gameDataRequest());
  server.respondTo(ServerCall::AchievementSets, {404, R"({"Success":false,"Code":"not_found"})"});

  askAndSave(gameDataRequest());

  EXPECT_FALSE(game().has_value());
  EXPECT_TRUE(list(CORE_SET).empty());
}

TEST_F(AchievementDataRepositoryTest, SharedSetComesFromTheNewestGameData) {
  askAndSave(gameDataRequest(SPECIALTY_HASH));
  auto reply = parseReply(ask(gameDataRequest(BASE_HASH)));
  reply["Sets"][0]["Achievements"][0]["Title"] = "Renamed";

  saveGameData(BASE_HASH, reply);

  EXPECT_EQ(achievement(MULTI_FIRST, MULTI_CORE_SET).title, "Renamed");
}

TEST_F(AchievementDataRepositoryTest, EachHashShowsOnlyTheSetsItLoads) {
  askAndSave(gameDataRequest(BASE_HASH));
  askAndSave(gameDataRequest(SPECIALTY_HASH));

  const auto base = game(BASE_HASH);
  const auto specialty = game(SPECIALTY_HASH);

  ASSERT_TRUE(base.has_value());
  ASSERT_TRUE(specialty.has_value());
  EXPECT_EQ(base->gameId, MULTI_GAME_ID);
  EXPECT_EQ(specialty->gameId, MULTI_GAME_ID);
  EXPECT_EQ(setIdsOf(*base), std::vector{MULTI_CORE_SET});
  EXPECT_EQ(setIdsOf(*specialty), (std::vector{MULTI_CORE_SET, SPECIALTY_SET}));
  EXPECT_EQ(specialty->sets[1].type, SetType::Specialty);
}

TEST_F(AchievementDataRepositoryTest, CoreSetComesFirstWhateverTheServersOrder) {
  auto reply = parseReply(ask(gameDataRequest(SPECIALTY_HASH)));
  std::reverse(reply["Sets"].begin(), reply["Sets"].end());

  saveGameData(SPECIALTY_HASH, reply);

  ASSERT_TRUE(game(SPECIALTY_HASH).has_value());
  EXPECT_EQ(setIdsOf(*game(SPECIALTY_HASH)), (std::vector{MULTI_CORE_SET, SPECIALTY_SET}));
}

TEST_F(AchievementDataRepositoryTest, SessionReplyShowsWhatThePlayerEarned) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, SECOND_CORE, false);

  loadOnline();

  const auto core = set(CORE_SET);
  EXPECT_EQ(core.numEarned, 2u);
  EXPECT_EQ(core.pointsEarned, 15u);
  EXPECT_EQ(core.numEarnedHardcore, 1u);
  EXPECT_EQ(core.pointsEarnedHardcore, 5u);
  EXPECT_EQ(set(BONUS_SET).numEarned, 0u);
}

TEST_F(AchievementDataRepositoryTest, ServerUnlockKeepsItsTime) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, SECOND_CORE, false);

  loadOnline();

  const auto hardcore = achievement(FIRST_CORE);
  const auto casual = achievement(SECOND_CORE);
  ASSERT_TRUE(hardcore.earnedAt.has_value());
  ASSERT_TRUE(hardcore.earnedHardcoreAt.has_value());
  EXPECT_EQ(unixOf(*hardcore.earnedAt), serverUnlockTime(FIRST_CORE));
  EXPECT_EQ(unixOf(*hardcore.earnedHardcoreAt), serverUnlockTime(FIRST_CORE));
  ASSERT_TRUE(casual.earnedAt.has_value());
  EXPECT_EQ(unixOf(*casual.earnedAt), serverUnlockTime(SECOND_CORE));
  EXPECT_FALSE(casual.earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, OtherPlayersUnlocksAreNotShown) {
  server.giveUnlock(SOMEONE_ELSE, FIRST_CORE, true);

  loadOnline(GAME_HASH, USERNAME);
  loadOnline(GAME_HASH, SOMEONE_ELSE);

  EXPECT_EQ(set(CORE_SET, GAME_HASH, USERNAME).numEarned, 0u);
  EXPECT_EQ(set(CORE_SET, GAME_HASH, SOMEONE_ELSE).numEarned, 1u);
  EXPECT_FALSE(achievement(FIRST_CORE, CORE_SET, USERNAME).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, PlayerNamesIgnoreCase) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  loadOnline();

  EXPECT_EQ(set(CORE_SET, GAME_HASH, "PLAYER").numEarned, 1u);
}

TEST_F(AchievementDataRepositoryTest, LoggedUnlockShows) {
  loadOnline();

  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, false)).has_value());

  const auto found = achievement(FIRST_CORE);
  ASSERT_TRUE(found.earnedAt.has_value());
  EXPECT_NEAR(unixOf(*found.earnedAt), unixNow(), 5);
  EXPECT_FALSE(found.earnedHardcoreAt.has_value());
  EXPECT_EQ(set(CORE_SET).numEarned, 1u);
}

TEST_F(AchievementDataRepositoryTest, HardcoreEntryCountsAsHardcore) {
  loadOnline();

  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());

  const auto found = achievement(FIRST_CORE);
  EXPECT_TRUE(found.earnedAt.has_value());
  EXPECT_TRUE(found.earnedHardcoreAt.has_value());
  EXPECT_EQ(set(CORE_SET).numEarnedHardcore, 1u);
}

TEST_F(AchievementDataRepositoryTest, DemotedEntryCountsAsCasual) {
  loadOnline();
  const auto entry = logUnlock(awardRequest(FIRST_CORE, true));
  ASSERT_TRUE(entry.has_value());

  repository().demote(SESSION_ID);

  const auto found = achievement(FIRST_CORE);
  EXPECT_TRUE(found.earnedAt.has_value());
  EXPECT_FALSE(found.earnedHardcoreAt.has_value());
  EXPECT_EQ(set(CORE_SET).numEarnedHardcore, 0u);
}

TEST_F(AchievementDataRepositoryTest, AcceptedEntryDoesNotRebuildTheGame) {
  checkRebuildAtEnd = false;
  loadOnline();
  const auto award = awardRequest(FIRST_CORE, true);
  const auto entry = logUnlock(award);
  ASSERT_TRUE(entry.has_value());
  SQLite::Database(databasePath().string(), SQLite::OPEN_READWRITE, 5000)
      .exec("UPDATE achievements SET title = 'Kept'");

  ASSERT_TRUE(repository().recordResult(*entry, ask(award)));

  EXPECT_EQ(achievement(FIRST_CORE).title, "Kept");
  EXPECT_TRUE(achievement(FIRST_CORE).earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, RefusedEntryIsNotShown) {
  loadOnline();
  const auto entry = logUnlock(awardRequest(FIRST_CORE, false));
  ASSERT_TRUE(entry.has_value());

  ASSERT_TRUE(repository().recordResult(*entry, REFUSED));

  EXPECT_FALSE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, DemotingEveryUnsentUnlockCountsThemAsCasual) {
  loadOnline();
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());

  repository().demoteAll();

  const auto found = achievement(FIRST_CORE);
  EXPECT_TRUE(found.earnedAt.has_value());
  EXPECT_FALSE(found.earnedHardcoreAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, UnlockWithoutASavedSessionStaysShownWhenTheGameRefreshes) {
  askAndSave(gameDataRequest());
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, false)).has_value());

  askAndSave(gameDataRequest());

  EXPECT_TRUE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, SentEntryStaysShown) {
  loadOnline();

  sendUnlock(awardRequest(FIRST_CORE, false));

  EXPECT_TRUE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, ResetOnTheSiteGoesAway) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  loadOnline();
  server.resetUnlock(USERNAME, FIRST_CORE);

  askAndSave(sessionRequest());

  EXPECT_FALSE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, EntrySentBeforeTheSessionReplyDoesNotUndoAReset) {
  loadOnline();
  sendUnlock(awardRequest(FIRST_CORE, false));
  server.resetUnlock(USERNAME, FIRST_CORE);

  askAndSave(sessionRequest());

  EXPECT_FALSE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, UnsentEntryStaysShownAfterANewerSessionReply) {
  loadOnline();
  const auto entry = logUnlock(awardRequest(FIRST_CORE, false));
  ASSERT_TRUE(entry.has_value());

  askAndSave(sessionRequest());

  EXPECT_TRUE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, HardcoreEntryOnACasualUnlockKeepsBothTimes) {
  server.giveUnlock(USERNAME, FIRST_CORE, false);
  loadOnline();

  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());

  const auto found = achievement(FIRST_CORE);
  ASSERT_TRUE(found.earnedAt.has_value());
  ASSERT_TRUE(found.earnedHardcoreAt.has_value());
  EXPECT_EQ(unixOf(*found.earnedAt), serverUnlockTime(FIRST_CORE));
  EXPECT_NEAR(unixOf(*found.earnedHardcoreAt), unixNow(), 5);
}

TEST_F(AchievementDataRepositoryTest, UnlockCountsInEveryHashThatLoadsItsSet) {
  server.giveUnlock(USERNAME, MULTI_FIRST, false);
  loadOnline(BASE_HASH);

  askAndSave(gameDataRequest(SPECIALTY_HASH));

  EXPECT_EQ(set(MULTI_CORE_SET, SPECIALTY_HASH).numEarned, 1u);
}

TEST_F(AchievementDataRepositoryTest, NewestSessionOfAnyHashDecidesTheSet) {
  server.giveUnlock(USERNAME, MULTI_FIRST, false);
  server.giveUnlock(USERNAME, SPECIALTY, false);
  loadOnline(SPECIALTY_HASH);
  server.resetUnlock(USERNAME, MULTI_FIRST);

  loadOnline(BASE_HASH);

  EXPECT_EQ(set(MULTI_CORE_SET, SPECIALTY_HASH).numEarned, 0u);
  EXPECT_EQ(set(SPECIALTY_SET, SPECIALTY_HASH).numEarned, 1u);
  EXPECT_FALSE(achievement(MULTI_FIRST, MULTI_CORE_SET).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, EntryLoggedBeforeACrashShowsAfterRestart) {
  loadOnline();
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, false)).has_value());

  reopen();

  EXPECT_TRUE(achievement(FIRST_CORE).earnedAt.has_value());
}

TEST_F(AchievementDataRepositoryTest, WhatWasSavedBeforeTheTablesExistedShows) {
  server.giveUnlock(USERNAME, SECOND_CORE, false);
  loadOnline();
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());
  backToVersionOne();

  repository();

  ASSERT_TRUE(game().has_value());
  EXPECT_EQ(game()->title, GAME_TITLE);
  EXPECT_EQ(set(CORE_SET).numEarned, 2u);
  EXPECT_EQ(set(CORE_SET).numEarnedHardcore, 1u);
}

TEST_F(AchievementDataRepositoryTest, SavingGameDataPublishesThatItsGameChanged) {
  askAndSave(gameDataRequest());

  ASSERT_TRUE(events.has<AchievementDataChangedEvent>());
  EXPECT_EQ(events.last<AchievementDataChangedEvent>()->gameId, GAME_ID);
}

TEST_F(AchievementDataRepositoryTest, LoggingAnUnlockPublishesThatItsGameChanged) {
  loadOnline();
  events.clear();

  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, false)).has_value());

  ASSERT_TRUE(events.has<AchievementDataChangedEvent>());
  EXPECT_EQ(events.last<AchievementDataChangedEvent>()->gameId, GAME_ID);
}

TEST_F(AchievementDataRepositoryTest, UnlockInAGameWithNoSavedDataPublishesNothing) {
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, false)).has_value());

  EXPECT_FALSE(events.has<AchievementDataChangedEvent>());
}

TEST_F(AchievementDataRepositoryTest, HashMovedToAnotherGamePublishesBothGames) {
  askAndSave(gameDataRequest(GAME_HASH));
  events.clear();

  saveGameData(GAME_HASH, parseReply(ask(gameDataRequest(EMPTY_GAME_HASH))));

  std::vector<unsigned> changed;
  for (const auto &event : events.all<AchievementDataChangedEvent>()) {
    changed.push_back(event.gameId);
  }
  std::ranges::sort(changed);
  EXPECT_EQ(changed, (std::vector{GAME_ID, EMPTY_GAME_ID}));
}

TEST_F(AchievementDataRepositoryTest, DemotingNothingPublishesNothing) {
  loadOnline();
  events.clear();

  repository().demote(SESSION_ID);

  EXPECT_FALSE(events.has<AchievementDataChangedEvent>());
}

TEST_F(AchievementDataRepositoryTest, UnlockIsStillLoggedWhenTheDataTablesFail) {
  loadOnline();
  breakDataTables();

  const auto entry = logUnlock(awardRequest(FIRST_CORE, false));

  ASSERT_TRUE(entry.has_value());
  EXPECT_EQ(repository().unlocksOf(USERNAME).size(), 1u);
}

TEST_F(AchievementDataRepositoryTest, ReplyIsStillSavedWhenTheDataTablesFail) {
  loadOnline();
  breakDataTables();
  server.giveUnlock(USERNAME, FIRST_CORE, false);

  askAndSave(sessionRequest());

  const auto saved = repository().getResponse(sessionRequest());
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(parseReply(*saved)["Unlocks"].size(), 1u);
}

TEST_F(AchievementDataRepositoryTest, ResultIsStillRecordedWhenTheDataTablesFail) {
  loadOnline();
  const auto entry = logUnlock(awardRequest(FIRST_CORE, false));
  ASSERT_TRUE(entry.has_value());
  breakDataTables();

  EXPECT_TRUE(repository().recordResult(*entry, REFUSED));
  EXPECT_TRUE(repository().unlocksOf(USERNAME).empty());
}

TEST_F(AchievementDataRepositoryTest, DemotionIsStillRecordedWhenTheDataTablesFail) {
  loadOnline();
  ASSERT_TRUE(logUnlock(awardRequest(FIRST_CORE, true)).has_value());
  breakDataTables();

  repository().demote(SESSION_ID);

  EXPECT_EQ(repository().unconfirmedHardcoreIn(SESSION_ID), 0u);
}

TEST_F(AchievementDataRepositoryTest, RebuildingGivesTheSameRowsAsRefreshing) {
  server.giveUnlock(USERNAME, FIRST_CORE, true);
  server.giveUnlock(USERNAME, BONUS, false);
  server.giveUnlock(SOMEONE_ELSE, SECOND_CORE, false);
  server.giveUnlock(USERNAME, MULTI_FIRST, false);
  server.giveUnlock(USERNAME, SPECIALTY, true);

  loadOnline(GAME_HASH, USERNAME);
  loadOnline(GAME_HASH, SOMEONE_ELSE);
  loadOnline(SPECIALTY_HASH);
  loadOnline(BASE_HASH);
  loadOnline(EMPTY_GAME_HASH);
  askAndSave(gameDataRequest(UNKNOWN_HASH));

  sendUnlock(awardRequest(SECOND_CORE, false));
  const auto unsent = logUnlock(awardRequest(THIRD_CORE, true));
  const auto refused = logUnlock(awardRequest(MULTI_SECOND, false, BASE_HASH));
  ASSERT_TRUE(unsent.has_value());
  ASSERT_TRUE(refused.has_value());
  repository().recordResult(*refused, REFUSED);
  repository().demote(SESSION_ID);

  server.resetUnlock(USERNAME, BONUS);
  askAndSave(sessionRequest());

  expectRebuildToMatch();
}

TEST_F(AchievementDataRepositoryTest, SavedProgressShowsOnItsAchievement) {
  loadOnline();

  saveProgress(FIRST_CORE, 3, 10);

  const auto shown = achievement(FIRST_CORE).progress;
  ASSERT_TRUE(shown.has_value());
  EXPECT_EQ(shown->value, 3u);
  EXPECT_EQ(shown->target, 10u);
  EXPECT_EQ(shown->text, "3/10");
  EXPECT_EQ(shownProgress(SECOND_CORE), "nothing");
}

TEST_F(AchievementDataRepositoryTest, LatestProgressReplacesTheSavedValue) {
  loadOnline();
  saveProgress(FIRST_CORE, 8, 10);

  saveProgress(FIRST_CORE, 2, 10);

  EXPECT_EQ(shownProgress(FIRST_CORE), "2/10");
}

TEST_F(AchievementDataRepositoryTest, AchievementsLeftOutKeepTheirProgress) {
  loadOnline();
  repository().saveProgress(USERNAME, {{FIRST_CORE, Progress{3, 10, "3/10"}}, {SECOND_CORE, Progress{5, 20, "5/20"}}});

  saveProgress(FIRST_CORE, 4, 10);

  EXPECT_EQ(shownProgress(FIRST_CORE), "4/10");
  EXPECT_EQ(shownProgress(SECOND_CORE), "5/20");
}

TEST_F(AchievementDataRepositoryTest, EachPlayerSeesTheirOwnProgress) {
  loadOnline();

  saveProgress(FIRST_CORE, 3, 10);
  saveProgress(FIRST_CORE, 7, 10, SOMEONE_ELSE);

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
  EXPECT_EQ(shownProgress(FIRST_CORE, SOMEONE_ELSE), "7/10");
  EXPECT_EQ(shownProgress(SECOND_CORE, SOMEONE_ELSE), "nothing");
}

TEST_F(AchievementDataRepositoryTest, ProgressIgnoresTheCaseOfThePlayersName) {
  loadOnline();

  saveProgress(FIRST_CORE, 3, 10, "player");
  saveProgress(FIRST_CORE, 4, 10, "PLAYER");

  EXPECT_EQ(shownProgress(FIRST_CORE, "Player"), "4/10");
}

TEST_F(AchievementDataRepositoryTest, ProgressShowsOnAnEarnedAchievement) {
  loadOnline();
  sendUnlock(awardRequest(FIRST_CORE, false));

  saveProgress(FIRST_CORE, 9, 10);

  const auto shown = achievement(FIRST_CORE);
  EXPECT_TRUE(shown.earnedAt.has_value());
  ASSERT_TRUE(shown.progress.has_value());
  EXPECT_EQ(shown.progress->text, "9/10");
}

TEST_F(AchievementDataRepositoryTest, ProgressSurvivesTheGameRefreshing) {
  loadOnline();
  saveProgress(FIRST_CORE, 3, 10);

  loadOnline();

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
}

TEST_F(AchievementDataRepositoryTest, ProgressSavedBeforeItsGameDataShowsOnceItArrives) {
  saveProgress(FIRST_CORE, 3, 10);

  loadOnline();

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
}

TEST_F(AchievementDataRepositoryTest, ProgressIsKeptAcrossRestarts) {
  loadOnline();
  saveProgress(FIRST_CORE, 3, 10);

  reopen();

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
}

TEST_F(AchievementDataRepositoryTest, OlderDatabaseGetsTheProgressTable) {
  loadOnline();
  backToVersionOne();
  repository();

  saveProgress(FIRST_CORE, 3, 10);

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
}

TEST_F(AchievementDataRepositoryTest, SavingProgressPublishesThatItsGameChanged) {
  loadOnline();
  events.clear();

  saveProgress(FIRST_CORE, 3, 10);

  ASSERT_EQ(events.count<AchievementDataChangedEvent>(), 1u);
  EXPECT_EQ(events.last<AchievementDataChangedEvent>()->gameId, GAME_ID);
}

TEST_F(AchievementDataRepositoryTest, ProgressForAGameWithNoSavedDataPublishesNothing) {
  saveProgress(FIRST_CORE, 3, 10);

  EXPECT_FALSE(events.has<AchievementDataChangedEvent>());
}

TEST_F(AchievementDataRepositoryTest, ProgressIsStillSavedWhenTheDataTablesFail) {
  loadOnline();
  changeDatabase("DROP TABLE sets");
  repository();
  checkRebuildAtEnd = false;

  saveProgress(FIRST_CORE, 3, 10);

  EXPECT_EQ(shownProgress(FIRST_CORE), "3/10");
}

} // namespace firelight::achievements

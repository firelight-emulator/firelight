#include "offline_responses.hpp"

#include "query_params.hpp"
#include "reply_fields.hpp"

#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <functional>
#include <map>
#include <nlohmann/json.hpp>
#include <rc_api_request.h>
#include <set>
#include <vector>

namespace firelight::achievements {

namespace {

constexpr std::string PARAM_USER = "u";
constexpr std::string PARAM_ACHIEVEMENT_ID = "a";
constexpr std::string PARAM_HARDCORE = "h";
constexpr std::string PARAM_GAME_HASH = "m";
constexpr std::string PARAM_SCORE = "s";

// The server adds this to the first set for clients it doesn't fully support, and leaves it out of its counts
constexpr uint32_t WARNING_ACHIEVEMENT_ID = 101000001;

enum class Mode { Casual, Hardcore };

struct Unlock {
  Mode mode = Mode::Casual;
  int64_t when = 0;
};

using Unlocks = std::map<uint32_t, Unlock>;

int64_t unixNow() {
  return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
}

nlohmann::json bodyOf(const std::optional<HttpResponse> &reply) {
  return reply ? nlohmann::json::parse(reply->body, nullptr, false) : nlohmann::json{};
}

nlohmann::json savedGameData(const IReplyCache &replyCache, const std::string &contentHash) {
  return bodyOf(
      replyCache.getResponse({.type = RequestType::AchievementSets, .body = "r=achievementsets&m=" + contentHash}));
}

Request sessionRequest(const std::string &username, const std::string &contentHash) {
  return {.type = RequestType::StartSession, .body = "r=startsession&u=" + username + "&m=" + contentHash};
}

struct SavedSet {
  unsigned id = 0;
  std::vector<uint32_t> achievementIds;
};

std::vector<SavedSet> setsIn(const nlohmann::json &gameData) {
  std::vector<SavedSet> sets;
  for (const auto &set : listIn(gameData, "Sets")) {
    auto &ids = sets.emplace_back(static_cast<unsigned>(numberIn(set, "AchievementSetId"))).achievementIds;
    for (const auto &achievement : listIn(set, "Achievements")) {
      if (const auto id = static_cast<uint32_t>(numberIn(achievement, "ID")); id < WARNING_ACHIEVEMENT_ID) {
        ids.push_back(id);
      }
    }
  }
  return sets;
}

void add(Unlocks &unlocks, const uint32_t id, const Unlock unlock) {
  if (id == 0) {
    return;
  }
  if (const auto [it, added] = unlocks.try_emplace(id, unlock); !added && unlock.mode > it->second.mode) {
    it->second = unlock;
  }
}

Unlocks unlocksIn(const nlohmann::json &session) {
  Unlocks unlocks;
  for (const auto &[list, mode] : {std::pair{"Unlocks", Mode::Casual}, std::pair{"HardcoreUnlocks", Mode::Hardcore}}) {
    for (const auto &unlock : listIn(session, list)) {
      add(unlocks, static_cast<uint32_t>(numberIn(unlock, "ID")), {mode, numberIn(unlock, "When")});
    }
  }
  return unlocks;
}

void add(Unlocks &unlocks, const LoggedUnlock &logged) {
  add(unlocks, logged.achievementId,
      {logged.hardcore && !logged.demoted ? Mode::Hardcore : Mode::Casual, logged.unlockedAt});
}

Unlocks knownUnlocks(const IReplyCache &replyCache, const IUnlockLog &log, const std::string &username,
                     const std::string &contentHash, const std::vector<SavedSet> &sets,
                     const std::function<bool(const LoggedUnlock &)> &wanted) {
  const auto ownSession = sessionRequest(username, contentHash);
  const auto ownOrder = replyCache.savedOrder(ownSession);
  auto unlocks = unlocksIn(bodyOf(replyCache.getResponse(ownSession)));

  // Another hash with the same set can have a newer session than this one
  std::map<uint32_t, std::optional<int64_t>> orders;
  for (const auto &set : sets) {
    const auto session = replyCache.latestSession(username, set.id);
    if (!session) {
      continue;
    }

    const auto latest = unlocksIn(nlohmann::json::parse(session->body, nullptr, false));
    for (const auto id : set.achievementIds) {
      orders[id] = session->order;
      unlocks.erase(id);
      if (const auto it = latest.find(id); it != latest.end()) {
        unlocks.insert(*it);
      }
    }
  }

  for (const auto &logged : log.unlocksOf(username)) {
    const auto it = orders.find(logged.achievementId);
    if (isNewerThanReply(logged, it == orders.end() ? ownOrder : it->second) && wanted(logged)) {
      add(unlocks, logged);
    }
  }
  return unlocks;
}

} // namespace

HttpResponse generateStartSessionResponse(const Request &request, const IReplyCache &replyCache,
                                          const IUnlockLog &log) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto contentHash = paramOf(params, PARAM_GAME_HASH);

  const auto sets = setsIn(savedGameData(replyCache, contentHash));
  std::set<uint32_t> inThisHash;
  for (const auto &set : sets) {
    inThisHash.insert(set.achievementIds.begin(), set.achievementIds.end());
  }
  const auto unlocks = knownUnlocks(replyCache, log, username, contentHash, sets, [&](const LoggedUnlock &logged) {
    return inThisHash.contains(logged.achievementId) || logged.contentHash == contentHash;
  });

  auto hardcore = nlohmann::json::array();
  auto casual = nlohmann::json::array();
  for (const auto &[id, unlock] : unlocks) {
    (unlock.mode == Mode::Hardcore ? hardcore : casual).push_back({{"ID", id}, {"When", unlock.when}});
  }

  return HttpResponse{.status = 200,
                      .body = nlohmann::json{{"Success", true},
                                             {"HardcoreUnlocks", hardcore},
                                             {"Unlocks", casual},
                                             {"ServerNow", unixNow()}}
                                  .dump()};
}

HttpResponse generateAwardAchievementResponse(const Request &request, const IReplyCache &replyCache,
                                              const IUnlockLog &log) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto contentHash = paramOf(params, PARAM_GAME_HASH);
  const auto achievementId = parseId(paramOf(params, PARAM_ACHIEVEMENT_ID));
  const auto mode = paramOf(params, PARAM_HARDCORE) == "1" ? Mode::Hardcore : Mode::Casual;

  if (!achievementId) {
    return HttpResponse{.status = RC_API_SERVER_RESPONSE_CLIENT_ERROR, .body = "No achievement to unlock"};
  }

  nlohmann::json reply{{"Success", true}, {"AchievementID", *achievementId}};

  // The replayed sign in already counts this unlock, since it was written to the log before this reply is built
  if (const auto signIn = replyCache.createLoginResponse(username, {}); signIn.status == 200) {
    const auto body = nlohmann::json::parse(signIn.body, nullptr, false);
    reply["Score"] = numberIn(body, "Score");
    reply["SoftcoreScore"] = numberIn(body, "SoftcoreScore");
  }

  const auto sets = setsIn(savedGameData(replyCache, contentHash));
  auto unlocks = knownUnlocks(replyCache, log, username, contentHash, sets, [](const LoggedUnlock &) { return true; });
  add(unlocks, *achievementId, {mode, unixNow()});

  // Left out when the set isn't known, so rcheevos doesn't mistake an unknown count for a completed set
  for (const auto &[setId, achievementIds] : sets) {
    if (std::ranges::find(achievementIds, *achievementId) == achievementIds.end()) {
      continue;
    }

    reply["AchievementsRemaining"] = std::ranges::count_if(achievementIds, [&](const uint32_t id) {
      const auto it = unlocks.find(id);
      return it == unlocks.end() || it->second.mode < mode;
    });
    break;
  }

  return HttpResponse{.status = 200, .body = reply.dump()};
}

HttpResponse generateLeaderboardEntryResponse(const Request &request) {
  const auto score = std::strtoll(paramOf(parseQueryParams(request.body), PARAM_SCORE).c_str(), nullptr, 10);
  const nlohmann::json response{{"Score", score},
                                {"BestScore", score},
                                {"RankInfo", {{"Rank", 0}, {"NumEntries", 0}}},
                                {"TopEntries", nlohmann::json::array()}};
  return HttpResponse{.status = 200, .body = nlohmann::json{{"Success", true}, {"Response", response}}.dump()};
}

HttpResponse generateGenericSuccessResponse(const Request &request) {
  return HttpResponse{.status = 200, .body = nlohmann::json{{"Success", true}}.dump()};
}

} // namespace firelight::achievements

#include "offline_responses.hpp"

#include "query_params.hpp"
#include "reply_fields.hpp"

#include <algorithm>
#include <chrono>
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

nlohmann::json savedGameData(const IReplyCache &replyCache, const std::string &fileHash) {
  return bodyOf(
      replyCache.getResponse({.type = RequestType::AchievementSets, .body = "r=achievementsets&m=" + fileHash}));
}

nlohmann::json savedSession(const IReplyCache &replyCache, const std::string &username, const std::string &fileHash) {
  return bodyOf(replyCache.getResponse(
      {.type = RequestType::StartSession, .body = "r=startsession&u=" + username + "&m=" + fileHash}));
}

std::vector<std::vector<uint32_t>> setsIn(const nlohmann::json &gameData) {
  std::vector<std::vector<uint32_t>> sets;
  for (const auto &set : listIn(gameData, "Sets")) {
    auto &ids = sets.emplace_back();
    for (const auto &achievement : listIn(set, "Achievements")) {
      ids.push_back(static_cast<uint32_t>(numberIn(achievement, "ID")));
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

} // namespace

HttpResponse generateStartSessionResponse(const Request &request, const IReplyCache &replyCache,
                                          const IUnlockLog &log) {
  const auto params = parseQueryParams(request.body);
  const auto username = paramOf(params, PARAM_USER);
  const auto fileHash = paramOf(params, PARAM_GAME_HASH);

  auto unlocks = unlocksIn(savedSession(replyCache, username, fileHash));

  std::set<uint32_t> inThisFile;
  for (const auto &set : setsIn(savedGameData(replyCache, fileHash))) {
    inThisFile.insert(set.begin(), set.end());
  }
  for (const auto &logged : log.unlocksOf(username)) {
    if (inThisFile.contains(logged.achievementId) || logged.fileHash == fileHash) {
      add(unlocks, logged);
    }
  }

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
  const auto fileHash = paramOf(params, PARAM_GAME_HASH);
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

  auto unlocks = unlocksIn(savedSession(replyCache, username, fileHash));
  for (const auto &logged : log.unlocksOf(username)) {
    add(unlocks, logged);
  }

  add(unlocks, *achievementId, {mode, unixNow()});

  // Left out when the set isn't known, so rcheevos doesn't mistake an unknown count for a completed set
  for (const auto &set : setsIn(savedGameData(replyCache, fileHash))) {
    if (std::ranges::find(set, *achievementId) == set.end()) {
      continue;
    }

    reply["AchievementsRemaining"] = std::ranges::count_if(set, [&](const uint32_t id) {
      const auto it = unlocks.find(id);
      return it == unlocks.end() || it->second.mode < mode;
    });
    break;
  }

  return HttpResponse{.status = 200, .body = reply.dump()};
}

HttpResponse generateGenericSuccessResponse(const Request &request) {
  return HttpResponse{.status = 200, .body = nlohmann::json{{"Success", true}}.dump()};
}

} // namespace firelight::achievements

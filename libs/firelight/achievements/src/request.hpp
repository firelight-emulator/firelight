#pragma once

#include <firelight/http_client.hpp>

#include <cstdint>
#include <functional>
#include <optional>
#include <string>

namespace firelight::achievements {
using ReplyCallback = std::function<void(const HttpResponse &response)>;

enum class RequestType { Login, AchievementSets, StartSession, AwardAchievement, Ping, SubmitLeaderboardEntry, Unknown };

struct Request {
  RequestType type;
  std::string url;
  std::string body;
  std::string contentType;
  ReplyCallback onReply;
  std::optional<int64_t> logEntryId;
};

}


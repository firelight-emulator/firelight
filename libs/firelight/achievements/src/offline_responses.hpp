#pragma once

#include "request.hpp"
#include "reply_cache.hpp"
#include "unlock_log.hpp"

namespace firelight::achievements {

HttpResponse generateStartSessionResponse(const Request &request, const IReplyCache &replyCache, const IUnlockLog &log);
HttpResponse generateAwardAchievementResponse(const Request &request, const IReplyCache &replyCache, const IUnlockLog &log);
HttpResponse generateLeaderboardEntryResponse(const Request &request);
HttpResponse generateGenericSuccessResponse(const Request &request);

}
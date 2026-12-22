#pragma once

#include "request.hpp"

#include <firelight/achievements/types.hpp>

#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace firelight::achievements {

struct LoggedUnlock {
  int64_t id = 0;
  uint32_t achievementId = 0;
  std::string contentHash;
  bool hardcore = false;
  bool demoted = false;
  bool sent = false;

  /// Where the result falls in the count the log shares with the reply cache's saved replies
  int64_t sentOrder = 0;
  int64_t unlockedAt = 0;
};

inline bool isNewerThanReply(const LoggedUnlock &entry, const std::optional<int64_t> &replyOrder) {
  return !entry.sent || !replyOrder || entry.sentOrder > *replyOrder;
}

class IUnlockLog {
public:
  virtual ~IUnlockLog() = default;
  virtual std::optional<int64_t> record(const Request &request, int64_t sessionId) = 0;

  /// Returns false when its not marked as sent for any reason
  virtual bool recordResult(int64_t entryId, const HttpResponse &response) = 0;

  [[nodiscard]] virtual std::vector<LoggedUnlock> unlocksOf(const std::string &username) const = 0;

  [[nodiscard]] virtual std::vector<LoggedUnlock> unsentOf(const std::string &username) const = 0;

  /// Hardcore entries from the session that are neither sent nor demoted
  [[nodiscard]] virtual unsigned unconfirmedHardcoreIn(int64_t sessionId) const = 0;

  virtual void demote(int64_t sessionId) = 0;
  virtual void demoteAll() = 0;

  /// Replaces what was saved for each achievement given, by achievement id. Achievements left out keep theirs.
  /// Returns false when nothing was saved
  virtual bool saveProgress(const std::string &username, const std::map<uint32_t, Progress> &progress) = 0;
};

} // namespace firelight::achievements

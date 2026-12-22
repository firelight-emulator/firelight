#pragma once

#include "reply_cache.hpp"
#include "unlock_log.hpp"

#include <firelight/achievements/achievement_data.hpp>
#include <firelight/achievements/credential_store.hpp>

#include <SQLiteCpp/Database.h>
#include <memory>
#include <mutex>
#include <string>

namespace firelight::achievements {

class SqliteAchievementRepository final : public IReplyCache, public IUnlockLog, public IAchievementData {
public:
  explicit SqliteAchievementRepository(const std::string &dbPath);

  /// ----- Reply cache -----
  void saveResponse(const Request &request, const HttpResponse &response) override;
  std::optional<HttpResponse> getResponse(const Request &request) const override;
  std::optional<int64_t> savedOrder(const Request &request) const override;
  std::optional<SavedSession> latestSession(const std::string &username, unsigned setId) const override;
  HttpResponse createLoginResponse(const std::string &username, const std::string &token) const override;
  std::optional<Scores> scoresOf(const std::string &username) const override;

  /// ----- Unlock log -----
  std::optional<int64_t> record(const Request &request, int64_t sessionId) override;
  bool recordResult(int64_t entryId, const HttpResponse &response) override;
  std::vector<LoggedUnlock> unlocksOf(const std::string &username) const override;
  std::vector<LoggedUnlock> unsentOf(const std::string &username) const override;
  [[nodiscard]] unsigned unconfirmedHardcoreIn(int64_t sessionId) const override;
  void demote(int64_t sessionId) override;
  void demoteAll() override;
  bool saveProgress(const std::string &username, const std::map<uint32_t, Progress> &progress) override;

  /// ----- Achievement data -----
  std::optional<GameSummary> getGameSummary(const std::string &username, const std::string &contentHash) const override;
  std::vector<AchievementInfo> getAchievements(const std::string &username, unsigned setId) const override;

private:
  mutable std::mutex m_mutex;
  std::unique_ptr<SQLite::Database> m_db;
  int64_t m_lastWriteOrder = 0;
};

} // namespace firelight::achievements

#pragma once
#include "account.hpp"
#include "achievement_data.hpp"
#include "credential_store.hpp"
#include "game_session.hpp"

#include <firelight/http_client.hpp>

#include <chrono>

namespace firelight::achievements {

struct ServiceConfig {
  std::string databasePath;
  IHttpClient &httpClient;
  ICredentialStore &credentialStore;
  std::chrono::milliseconds progressInterval = std::chrono::seconds(30);
  std::chrono::milliseconds idleInterval = std::chrono::seconds(2);
};

class IAchievementService {
public:
  virtual ~IAchievementService() = default;

  virtual IAccount &getAccount() = 0;
  [[nodiscard]] virtual const IAchievementData &getData() const = 0;

  [[nodiscard]] virtual std::unique_ptr<IGameSession> startSession(const std::string &contentHash, bool hardcore) = 0;

  virtual void syncNow() = 0;
  [[nodiscard]] virtual unsigned unsentUnlocks() const = 0;
};

std::unique_ptr<IAchievementService> createAchievementService(const ServiceConfig &config);

} // namespace firelight::achievements
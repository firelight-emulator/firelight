#pragma once
#include "account.hpp"
#include "game_session.hpp"
#include "credential_store.hpp"

#include <firelight/http_client.hpp>

namespace firelight::achievements {

struct ServiceConfig {
  std::string databasePath;
  std::string userAgentPrefix;
  IHttpClient &httpClient;
  ICredentialStore &credentialStore;
};

class IAchievementService {
public:
  virtual ~IAchievementService() = default;

  virtual IAccount &getAccount() = 0;

  [[nodiscard]] virtual std::unique_ptr<IGameSession> startSession(const std::string &contentHash, bool hardcore) = 0;

  virtual void syncNow() = 0;
  [[nodiscard]] virtual unsigned unsentUnlocks() const = 0;
};

std::unique_ptr<IAchievementService> createAchievementService(const ServiceConfig &config);

} // namespace firelight::achievements
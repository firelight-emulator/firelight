#pragma once

#include "sqlite_achievement_repository.hpp"
#include "game_session.hpp"

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/achievements/achievement_data.hpp>

#include <rcheevos_client.hpp>

namespace firelight::achievements {

class AchievementService final : public IAchievementService{
public:
  explicit AchievementService(const ServiceConfig &config);
  IAccount &getAccount() override;
  [[nodiscard]] const IAchievementData &getData() const override;

  [[nodiscard]] std::unique_ptr<IGameSession> startSession(const std::string &contentHash, bool hardcore) override {
    return std::make_unique<GameSession>(m_client, m_repository, contentHash, hardcore);
  }

  void syncNow() override;
  [[nodiscard]] unsigned unsentUnlocks() const override;

private:
  ICredentialStore &m_credentialStore;
  SqliteAchievementRepository m_repository;
  RcheevosGateway m_gateway;
  RcheevosClient m_client;
};
} // namespace firelight::achievements
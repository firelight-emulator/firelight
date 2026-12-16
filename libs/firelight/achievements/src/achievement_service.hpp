#pragma once

#include "game_session.hpp"

#include <firelight/achievements/achievement_service.hpp>

#include <rcheevos_client.hpp>

namespace firelight::achievements {

class AchievementService final : public IAchievementService {
public:
  explicit AchievementService(const ServiceConfig &config);
  IAccount &getAccount() override;

  [[nodiscard]] std::unique_ptr<IGameSession> startSession(const std::string &contentHash, bool hardcore) override {
    return std::make_unique<GameSession>(m_client, contentHash, hardcore);
  }

  void syncNow() override;
  [[nodiscard]] unsigned unsentUnlocks() const override;
private:
  RcheevosGateway m_gateway;
  RcheevosClient m_client;
};

}
#include "achievement_service.hpp"

namespace firelight::achievements {

AchievementService::AchievementService(const ServiceConfig &config)
    : m_gateway(config.httpClient), m_client(m_gateway, config.credentialStore) {}

IAccount &AchievementService::getAccount() {
  return m_client;
}

void AchievementService::syncNow() {}

unsigned AchievementService::unsentUnlocks() const {
  return 0;
}
} // namespace firelight::achievements
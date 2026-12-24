#include "achievement_service.hpp"

namespace firelight::achievements {

AchievementService::AchievementService(const ServiceConfig &config)
    : m_credentialStore(config.credentialStore), m_repository(config.databasePath),
      m_gateway(config.httpClient, m_credentialStore, m_repository, m_repository),
      m_client(m_gateway, m_credentialStore, m_repository, m_repository, config.progressInterval, config.idleInterval) {
}

IAccount &AchievementService::getAccount() { return m_client; }

const IAchievementData &AchievementService::getData() const { return m_repository; }

void AchievementService::syncNow() { m_gateway.sync(); }

unsigned AchievementService::unsentUnlocks() const {
  const auto credentials = m_credentialStore.loadCredentials();
  return credentials ? static_cast<unsigned>(m_repository.unsentOf(credentials->username).size()) : 0;
}

std::unique_ptr<IAchievementService> createAchievementService(const ServiceConfig &config) {
  return std::make_unique<AchievementService>(config);
}
} // namespace firelight::achievements
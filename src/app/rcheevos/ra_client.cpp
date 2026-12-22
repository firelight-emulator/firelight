#include "ra_client.hpp"

#include <firelight/achievements/achievement_service.hpp>

#include <QSettings>

namespace firelight::achievements {

void RAClient::loadGame(int platformId, const QString &contentMd5) {}

void RAClient::unloadGame() {}

void RAClient::doFrame(::libretro::ICore *core) {}

void RAClient::reset() {}

std::vector<uint8_t> RAClient::serializeState() { return {}; }

void RAClient::deserializeState(const std::vector<uint8_t> &state) {}

bool RAClient::loggedIn() const { return getAchievementService()->getAccount().user().has_value(); }

bool RAClient::hardcoreModeActive() const {
  return loggedIn() && QSettings().value("RetroAchievements/DefaultToHardcore", true).toBool();
}

} // namespace firelight::achievements

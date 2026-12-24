#include "retro_achievements_game_item.hpp"

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <library/user_library.hpp>

namespace firelight::achievements {
RetroAchievementsGameItem::RetroAchievementsGameItem(QObject *parent) : QObject(parent) {}

QString RetroAchievementsGameItem::getContentHash() const { return m_contentHash; }

void RetroAchievementsGameItem::setContentHash(const QString &contentHash) {
  if (m_contentHash == contentHash) {
    return;
  }

  const auto entry = getLibraryService()->getEntryWithContentHash(contentHash);
  if (!entry) {
    m_achievementSets.clear();
    return;
  }

  const auto platform = platforms::getPlatform(entry->platformId);
  if (!platform) {
    m_achievementSets.clear();
    return;
  }

  m_platform = *platform;
  m_platformName = QString::fromStdString(m_platform.name);

  const auto user = getAchievementService()->getAccount().user();
  const auto game = user ? getAchievementService()->getData().getGameSummary(user->username, contentHash.toStdString())
                         : std::nullopt;
  if (!game) {
    m_achievementSets.clear();
    return;
  }

  m_title = QString::fromStdString(game->title);
  m_iconUrl = QString::fromStdString(game->iconUrl);

  m_achievementSets.clear();
  for (const auto &set : game->sets) {
    if (set.numAchievements == 0) {
      continue;
    }

    const auto setItem = m_achievementSets.emplace_back(new AchievementSetItem(set, this));
    setItem->setHardcore(m_hardcore);
  }

  m_contentHash = contentHash;
  emit contentHashChanged();
}

QList<AchievementSetItem *> RetroAchievementsGameItem::getAchievementSets() const { return m_achievementSets; }
} // namespace firelight::achievements

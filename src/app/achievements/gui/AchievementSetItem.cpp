#include "AchievementSetItem.hpp"

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/platforms/platform_catalog.hpp>

namespace firelight::achievements {

QString AchievementSetItem::getContentHash() const { return m_contentHash; }

void AchievementSetItem::setContentHash(const QString &contentHash) {
  if (m_contentHash == contentHash) {
    return;
  }

  auto entry = getLibraryService()->getEntryWithContentHash(contentHash);
  if (!entry) {
    m_hasAchievements = false;
    return;
  }

  auto platform = platforms::getPlatform(entry->platformId);
  if (!platform) {
    m_hasAchievements = false;
    return;
  }

  m_platform = *platform;
  m_platformName = QString::fromStdString(m_platform.name);

  const auto user = getAchievementService()->getAccount().user();
  const auto &data = getAchievementService()->getData();
  const auto game = user ? data.getGameSummary(user->username, contentHash.toStdString()) : std::nullopt;
  if (!game || game->sets.empty()) {
    m_hasAchievements = false;
  } else {
    const auto &set = game->sets.front();
    m_setId = set.setId;
    m_setName = QString::fromStdString(game->title);
    m_iconUrl = QString::fromStdString(game->iconUrl);
    m_numAchievements = set.numAchievements;
    m_totalNumPoints = set.points;
    m_hasAchievements = m_numAchievements > 0;
    m_numEarned = set.numEarned;
    m_numEarnedHardcore = set.numEarnedHardcore;

    const auto achievements = data.getAchievements(user->username, set.setId);
    const QVector<gui::AchievementListModel::Item> items(achievements.begin(), achievements.end());

    m_achievementListModel =
        std::make_unique<gui::AchievementListModel>(items, this);
    m_achievementListModel->setHardcore(m_hardcore);
    m_sortFilterModel =
        std::make_unique<gui::AchievementListSortFilterModel>(this);
    m_sortFilterModel->setSourceModel(m_achievementListModel.get());
    m_sortFilterModel->setSortMethod("default");
    m_sortFilterModel->sort(0);
  }

  m_contentHash = contentHash;
  emit contentHashChanged();
}

gui::AchievementListSortFilterModel *
AchievementSetItem::getAchievements() const {
  return m_sortFilterModel.get();
}
} // namespace firelight::achievements
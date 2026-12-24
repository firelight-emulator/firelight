#include "AchievementSetItem.hpp"

#include <firelight/achievements/achievement_service.hpp>

namespace firelight::achievements {

AchievementSetItem::AchievementSetItem(const SetSummary &set, QObject *parent) : QObject(parent) {
  m_setId = set.setId;
  // rcheevos gives an untitled set the game's title
  if (set.type == SetType::Core) {
    m_setName = "Core Achievements";
  } else {
    m_setName = QString::fromStdString(set.title);
  }
  m_iconUrl = QString::fromStdString(set.iconUrl);
  m_numAchievements = set.numAchievements;
  m_totalNumPoints = set.points;
  m_hasAchievements = m_numAchievements > 0;
  m_numEarned = set.numEarned;
  m_numEarnedHardcore = set.numEarnedHardcore;

  QVector<gui::AchievementListModel::Item> items;
  if (const auto user = getAchievementService()->getAccount().user()) {
    const auto achievements = getAchievementService()->getData().getAchievements(user->username, set.setId);
    items.assign(achievements.begin(), achievements.end());
  }

  m_achievementListModel = std::make_unique<gui::AchievementListModel>(items, this);
  m_achievementListModel->setHardcore(m_hardcore);
  m_sortFilterModel = std::make_unique<gui::AchievementListSortFilterModel>(this);
  m_sortFilterModel->setSourceModel(m_achievementListModel.get());
  m_sortFilterModel->setSortMethod("default");
  m_sortFilterModel->sort(0);

  emit setIdChanged();
}

gui::AchievementListSortFilterModel *AchievementSetItem::getAchievements() const { return m_sortFilterModel.get(); }
} // namespace firelight::achievements

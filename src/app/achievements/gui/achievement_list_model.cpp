#include "achievement_list_model.hpp"

#include <QDateTime>
#include <utility>

namespace firelight::gui {
AchievementListModel::AchievementListModel(const QVector<Item> &items,
                                           QObject *parent)
    : QAbstractListModel(parent) {
  m_items = items;
}

QHash<int, QByteArray> AchievementListModel::roleNames() const {
  QHash<int, QByteArray> roles;
  roles[Id] = "achievementId";
  roles[Name] = "name";
  roles[Description] = "description";
  roles[ImageUrl] = "iconUrl";
  roles[Earned] = "earned";
  roles[EarnedDate] = "earnedDate";
  roles[EarnedTimestamp] = "earnedTimestamp";
  roles[Points] = "points";
  roles[Type] = "type";
  roles[DisplayOrder] = "displayOrder";
  return roles;
}

int AchievementListModel::rowCount(const QModelIndex &parent) const {
  return m_items.size();
}

QVariant AchievementListModel::data(const QModelIndex &index, int role) const {
  if (role < Qt::UserRole || index.row() >= m_items.size()) {
    return QVariant{};
  }

  const auto item = m_items.at(index.row());

  const auto &earnedAt = m_hardcore ? item.earnedHardcoreAt : item.earnedAt;
  const qint64 earnedSeconds = earnedAt ? std::chrono::system_clock::to_time_t(*earnedAt) : 0;

  switch (role) {
  case Id:
    return item.id;
  case Name:
    return QString::fromStdString(item.title);
  case Description:
    return QString::fromStdString(item.description);
  case ImageUrl:
    return QString::fromStdString(item.badgeUrl);
  case Earned:
    return earnedAt.has_value();
  case EarnedDate:
    return QDateTime::fromSecsSinceEpoch(earnedSeconds).toString("MM/dd/yyyy hh:mm ap");
  case EarnedTimestamp:
    return earnedSeconds;
  case Points:
    return item.points;
  case Type: {
    if (item.type == "missable") {
      return QStringLiteral("Missable");
    }

    if (item.type == "progression") {
      return QStringLiteral("Progression");
    }

    if (item.type == "win") {
      return QStringLiteral("Win condition");
    }

    return QString::fromStdString(item.type);
  }
  case DisplayOrder:
    return index.row();
  default:
    return {};
  }
}

int AchievementListModel::size() const { return m_items.size(); }
void AchievementListModel::setHardcore(const bool hardcore) {
  emit beginResetModel();
  m_hardcore = hardcore;
  emit endResetModel();
}
} // namespace firelight::gui

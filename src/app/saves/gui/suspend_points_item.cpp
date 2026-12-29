#include "suspend_points_item.hpp"

namespace firelight::saves {
QString SuspendPointsItem::getContentHash() const { return m_contentHash; }

void SuspendPointsItem::setContentHash(const QString &contentHash) {
  if (m_contentHash == contentHash) {
    return;
  }

  m_contentHash = contentHash;

  for (auto slot = 1; slot <= MAX_NUM_SUSPEND_POINTS; ++slot) {
    auto point = getSaveManager()->readSuspendPoint(m_contentHash.toStdString(), m_saveSlotNumber, slot);
    if (point.has_value()) {
      m_suspendPointsModel->updateData(slot - 1, point.value());
    }
  }

  emit suspendPointsChanged();
  emit contentHashChanged();
}

int SuspendPointsItem::getSaveSlotNumber() const { return m_saveSlotNumber; }

void SuspendPointsItem::setSaveSlotNumber(const int saveSlot) {
  if (m_saveSlotNumber == saveSlot) {
    return;
  }

  m_saveSlotNumber = saveSlot;

  for (auto slot = 1; slot <= MAX_NUM_SUSPEND_POINTS; ++slot) {
    auto point = getSaveManager()->readSuspendPoint(m_contentHash.toStdString(), m_saveSlotNumber, slot);
    if (point.has_value()) {
      m_suspendPointsModel->updateData(slot - 1, point.value());
    }
  }

  emit suspendPointsChanged();
  emit saveSlotNumberChanged();
}

SuspendPointListModel *SuspendPointsItem::getSuspendPoints() const { return m_suspendPointsModel; }
} // namespace firelight::saves

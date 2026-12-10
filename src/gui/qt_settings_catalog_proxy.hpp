#pragma once

#include <QObject>
#include <QStringList>

namespace firelight::gui {

// Read-only view of the settings catalog for QML
class QtSettingsCatalogProxy : public QObject {
  Q_OBJECT

public:
  explicit QtSettingsCatalogProxy(QObject *parent = nullptr);

  [[nodiscard]] Q_INVOKABLE QStringList groupsForPage(const QString &pageId) const;
};

} // namespace firelight::gui

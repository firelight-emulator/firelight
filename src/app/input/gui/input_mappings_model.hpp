#pragma once

#include <QAbstractListModel>
#include <firelight/input/input_service.hpp>
#include "service_accessor.hpp"

#include <manager_accessor.hpp>
#include <qqmlintegration.h>

namespace firelight::input {

class InputMappingsModel : public QAbstractListModel,
                           public ServiceAccessor {
  Q_OBJECT
  Q_PROPERTY(int profileId READ getProfileId WRITE setProfileId NOTIFY
                 profileIdChanged)
  Q_PROPERTY(int platformId READ getPlatformId WRITE setPlatformId NOTIFY
                 platformIdChanged)
  Q_PROPERTY(int controllerTypeId READ getControllerTypeId WRITE
                 setControllerTypeId NOTIFY controllerTypeIdChanged)

public:
  explicit InputMappingsModel(QObject *parent = nullptr);

  int rowCount(const QModelIndex &parent) const override;
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;

  int getProfileId() const;
  void setProfileId(int profileId);

  int getPlatformId() const;
  void setPlatformId(int platformId);

  int getControllerTypeId() const;
  void setControllerTypeId(int controllerTypeId);

  /// @param mappedInput A GamepadInput for a pad profile, a Key for a keyboard profile
  Q_INVOKABLE void setMapping(int row, int mappedInput);
  Q_INVOKABLE void setKeyMapping(int row, quint32 nativeScanCode, quint32 nativeVirtualKey);
  Q_INVOKABLE void resetToDefault(int row);
  Q_INVOKABLE void resetAllToDefault();
  Q_INVOKABLE void clearMapping(int row);

signals:
  void profileIdChanged();
  void platformIdChanged();
  void controllerTypeIdChanged();

private:
  enum Roles {
    Row = Qt::UserRole + 1,
    OriginalInputName,
    MappedInputName,
    IsDefault,
    HasConflict,
    ConflictingInputNames,
    HasMapping
  };

  struct Item {
    BindTarget target;
    QString originalInputName;
    std::optional<InputSource> source; // the first binding's, if the target is bound
    QString mappedInputName;
    bool isDefault = true;
    bool hasConflict = false;
    QStringList conflictingInputNames;
  };

  [[nodiscard]] const platforms::ControllerType *controllerType() const;
  [[nodiscard]] QString sourceName(const InputSource &source) const;
  void loadItem(Item &item) const;
  void itemChanged(int row);
  void checkForConflicts();
  void refreshMappings();

  InputService *m_inputService = nullptr;

  QList<Item> m_items;
  int m_profileId = -1;
  int m_platformId = -1;
  int m_controllerTypeId = -1;

  bool m_isKeyboard = false;
};

} // namespace firelight::input

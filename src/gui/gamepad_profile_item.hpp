#pragma once
#include "service_accessor.hpp"

#include <QAbstractListModel>
#include <QQuickItem>
#include <input/gui/input_mappings_model.hpp>

namespace firelight::gui {

class GamepadProfileItem : public QQuickItem, public ServiceAccessor {
  Q_OBJECT
  Q_PROPERTY(int profileId READ id WRITE setId NOTIFY profileIdChanged)
  Q_PROPERTY(QString name READ name WRITE setName NOTIFY nameChanged)
  Q_PROPERTY(
      bool isKeyboardProfile READ isKeyboardProfile NOTIFY profileIdChanged)

public:
  int id() const;
  void setId(int id);
  QString name() const;
  void setName(const QString &name);
  bool isKeyboardProfile() const;

  Q_INVOKABLE QAbstractListModel *
  getInputMappings(const int platformId, const int controllerTypeId) const {
    const auto model = new input::InputMappingsModel();
    model->setProfileId(m_id);
    model->setPlatformId(platformId);
    model->setControllerTypeId(controllerTypeId);

    return model;
  }

signals:
  void profileIdChanged(int id);
  void nameChanged(const QString &name);
  void isKeyboardProfileChanged();

private:
  int m_id = -1;
};

} // namespace firelight::gui

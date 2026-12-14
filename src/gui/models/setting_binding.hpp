#pragma once

#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QObject>
#include <QVariantList>

namespace firelight::settings {

class SettingBinding : public QObject {
  Q_OBJECT
  Q_PROPERTY(QString key READ key WRITE setKey NOTIFY keyChanged)
  Q_PROPERTY(QString value READ value WRITE setValue NOTIFY valueChanged)
  Q_PROPERTY(
      int controllerProfileId READ controllerProfileId WRITE setControllerProfileId NOTIFY controllerProfileIdChanged)
  Q_PROPERTY(QString label READ label NOTIFY keyChanged)
  Q_PROPERTY(QString description READ description NOTIFY keyChanged)
  Q_PROPERTY(QString longDescription READ longDescription NOTIFY keyChanged)
  Q_PROPERTY(QString defaultValue READ defaultValue NOTIFY keyChanged)
  Q_PROPERTY(QString widget READ widget NOTIFY keyChanged)
  Q_PROPERTY(QVariantList options READ options NOTIFY keyChanged)
  Q_PROPERTY(bool overridden READ overridden NOTIFY valueChanged)
  Q_PROPERTY(bool declared READ declared NOTIFY keyChanged)

public:
  explicit SettingBinding(QObject *parent = nullptr);

  [[nodiscard]] QString key() const;
  void setKey(const QString &key);

  [[nodiscard]] QString value() const;
  void setValue(const QString &value);

  int controllerProfileId() const;
  void setControllerProfileId(int profileId);

  [[nodiscard]] QString label() const;
  [[nodiscard]] QString description() const;
  [[nodiscard]] QString longDescription() const;
  [[nodiscard]] QString defaultValue() const;
  [[nodiscard]] QString widget() const;
  [[nodiscard]] QVariantList options() const;
  [[nodiscard]] bool overridden() const;
  [[nodiscard]] bool declared() const;

  Q_INVOKABLE void reset();

signals:
  void keyChanged();
  void valueChanged();
  void controllerProfileIdChanged();

private:
  void refresh();

  QString m_key;
  QString m_value;

  int m_controllerProfileId = -1;

  bool m_overridden = false;
  ScopedConnection m_changedConnection;
  ScopedConnection m_resetConnection;

  ScopedConnection m_controllerSettingChangedConnection;
  ScopedConnection m_controllerSettingResetConnection;
};

} // namespace firelight::settings

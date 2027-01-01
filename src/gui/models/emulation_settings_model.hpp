#pragma once
#include "service_accessor.hpp"

#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/setting_definition.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QAbstractListModel>
#include <QVariantHash>
#include <QVector>
#include <optional>
#include <string>

namespace firelight::settings {

class EmulationSettingsModel : public QAbstractListModel, public ServiceAccessor {
  Q_OBJECT
  Q_PROPERTY(int platformId READ getPlatformId WRITE setPlatformId NOTIFY platformIdChanged)
  Q_PROPERTY(int level READ getLevel WRITE setLevel NOTIFY levelChanged)
  Q_PROPERTY(QString contentHash READ getContentHash WRITE setContentHash NOTIFY contentHashChanged)
public:
  explicit EmulationSettingsModel(QObject *parent = nullptr);

  int getPlatformId() const;
  void setPlatformId(int platformId);

  int getLevel() const;
  void setLevel(int level);

  QString getContentHash() const;
  void setContentHash(const QString &contentHash);

  int rowCount(const QModelIndex &parent) const override;
  QVariant data(const QModelIndex &index, int role) const override;
  QHash<int, QByteArray> roleNames() const override;
  Qt::ItemFlags flags(const QModelIndex &index) const override;
  bool setData(const QModelIndex &index, const QVariant &value, int role) override;

  Q_INVOKABLE bool resetValue(int row);

signals:
  void platformIdChanged();
  void levelChanged();
  void contentHashChanged();

private:
  enum Roles {
    LabelRole = Qt::UserRole + 1,
    KeyRole,
    DescriptionRole,
    SectionRole,
    TypeRole,
    ValueRole,
    OptionsRole,
    MinValueRole,
    MaxValueRole,
    StepValueRole,
    RequiresRestartRole,
    OverriddenRole
  };

  struct Item {
    QString label;
    QString key;
    QString section;
    QString description;

    QString type;

    QString value;
    QString defaultValue;

    // Whether the edited tier stores its own value rather than inheriting one
    bool overridden = false;

    // Toggle
    QString trueValue = "true";
    QString falseValue = "false";

    QVector<QVariantHash> options;

    double minValue = 0.0;
    double maxValue = 0.0;
    double stepValue = 1.0;

    bool requiresRestart = false;
  };

  static std::optional<Item> itemFor(const SettingDefinition &definition);

  void rebuildItems();
  void refreshValues();

  bool resolve(Item &item) const;

  SettingsService *m_settingsService = SettingsService::instance();
  ScopedConnection m_platformSettingChangedConnection;
  ScopedConnection m_platformSettingResetConnection;
  ScopedConnection m_gameSettingChangedConnection;
  ScopedConnection m_gameSettingResetConnection;
  ScopedConnection m_globalSettingChangedConnection;
  ScopedConnection m_globalSettingResetConnection;

  QString m_contentHash;
  int m_platformId = -1;
  SettingsLevel m_level = Game;

  QVector<Item> m_items;
};
} // namespace firelight::settings

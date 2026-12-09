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

// The settings in the in-game menu, built from the settings catalog: the
// frontend settings the emulator applies, plus the settings of the core that
// runs the platform.
//
// Each row shows the value that applies at the tier being edited, falling back
// through the lower tiers (game -> platform -> global -> catalog default).
// `level` only chooses which tier an edit is written to (Game or Platform).
// A game-tier value shadows the platform tier, so resetValue() is how a game
// goes back to following its platform.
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

  // Removes the edited tier's value for a row, so it inherits again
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
    RequiresRestartRole,
    OverriddenRole
  };

  struct Item {
    QString label;
    QString key;
    QString section;
    QString description;

    // "toggle" or "combobox", the two delegates GameSettingsView.qml has
    QString type;

    // The stored string, e.g. "true" or "aspect-ratio-fill"
    QString value;
    QString defaultValue;

    // Whether the edited tier stores its own value rather than inheriting one
    bool overridden = false;

    // Toggle
    QString trueValue = "true";
    QString falseValue = "false";

    // Combo box
    QVector<QVariantHash> options;

    bool requiresRestart = false;
  };

  // Whether the in-game menu can show the setting, and as which delegate
  static std::optional<Item> itemFor(const SettingDefinition &definition);

  void rebuildItems();
  void refreshValues();

  // The value at the edited tier, else the closest lower tier, else the
  // catalog default. Fills item.value and item.overridden; true if either
  // changed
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

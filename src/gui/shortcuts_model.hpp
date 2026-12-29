#pragma once
#include "service_accessor.hpp"

#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <QAbstractListModel>
#include <vector>

namespace firelight::gui {

class ShortcutsModel : public QAbstractListModel, public ServiceAccessor {
  Q_OBJECT

  Q_PROPERTY(int profileId READ getProfileId WRITE setProfileId NOTIFY profileIdChanged)
  Q_PROPERTY(QString controllerType READ getControllerType WRITE setControllerType NOTIFY controllerTypeChanged)

public:
  explicit ShortcutsModel(QObject *parent = nullptr);

  [[nodiscard]] int getProfileId() const;
  void setProfileId(int profileId);

  [[nodiscard]] QString getControllerType() const;
  void setControllerType(const QString &controllerType);

  int rowCount(const QModelIndex &parent) const override;
  QVariant data(const QModelIndex &index, int role) const override;
  [[nodiscard]] QHash<int, QByteArray> roleNames() const override;

  /// Keyboard profiles take codes from keyFromNative, not Qt key codes
  Q_INVOKABLE void addBinding(const QString &shortcutId, QList<int> modifiers, int input);
  Q_INVOKABLE void clearBindings(const QString &shortcutId);

  Q_INVOKABLE void resetToDefault(const QString &shortcutId);

  Q_INVOKABLE QList<int> modifierCandidates() const;

  /// -1 for an unknown key, which addBinding would still save
  Q_INVOKABLE int keyFromNative(quint32 nativeScanCode, quint32 nativeVirtualKey) const;

signals:
  void profileIdChanged();
  void controllerTypeChanged();

private:
  enum Roles {
    ShortcutIdRole = Qt::UserRole + 1,
    NameRole,
    CategoryRole,
    ActivationRole,
    HasBindingRole,
    BindingsLabelRole,
    IsModifiedRole,
  };

  struct Item {
    QString id;
    QString name;
    QString category;
    int activation = 0;
    bool hasBinding = false;
    QString bindingsLabel;
    bool isModified = false;
  };

  void rebuild();
  void refreshRow(const QString &id);
  void updateBindings(Item &item) const;
  int indexOfId(const QString &id) const;
  QString labelForBindings(const std::vector<input::Binding> &bindings) const;
  [[nodiscard]] DeviceType deviceType() const;
  [[nodiscard]] std::vector<input::Binding> bindingsFor(const input::ShortcutId &id) const;

  int m_profileId = -1;
  platforms::ControllerTypeId m_controllerType = input::ANY_CONTROLLER;
  bool m_isKeyboard = false;
  QList<Item> m_items;
};

} // namespace firelight::gui

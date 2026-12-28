#include "shortcuts_model.hpp"

#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/input/key.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <algorithm>
#include <utility>

namespace firelight::gui {

ShortcutsModel::ShortcutsModel(QObject *parent) : QAbstractListModel(parent) { rebuild(); }

int ShortcutsModel::getProfileId() const { return m_profileId; }

void ShortcutsModel::setProfileId(const int profileId) {
  if (profileId == m_profileId) {
    return;
  }

  m_profileId = profileId;
  m_isKeyboard = m_profileId >= 0 && getInputService()->isKeyboardProfile(m_profileId);
  rebuild();
  emit profileIdChanged();
}

DeviceType ShortcutsModel::deviceType() const { return m_isKeyboard ? DeviceType::Keyboard : DeviceType::Gamepad; }

QString ShortcutsModel::getControllerType() const { return QString::fromStdString(m_controllerType.value); }

void ShortcutsModel::setControllerType(const QString &controllerType) {
  if (controllerType == getControllerType()) {
    return;
  }

  m_controllerType.value = controllerType.toStdString();
  rebuild();
  emit controllerTypeChanged();
}

std::vector<input::Binding> ShortcutsModel::bindingsFor(const input::ShortcutId &id) const {
  return m_profileId >= 0 ? getInputService()->getBindings(m_profileId, m_controllerType, input::shortcutTarget(id))
                          : std::vector<input::Binding>{};
}

QString ShortcutsModel::labelForBindings(const std::vector<input::Binding> &bindings) const {
  const auto label = [this](const int code) {
    return QString::fromStdString(m_isKeyboard ? input::keyLabel(static_cast<input::Key>(code))
                                               : input::displayName(static_cast<input::GamepadInput>(code)));
  };

  QStringList combos;
  for (const auto &[source, toggle, turbo, threshold] : bindings) {
    QStringList parts;
    for (const auto mod : source.modifiers) {
      parts << label(mod);
    }
    parts << label(source.code);
    combos << parts.join(" + ");
  }
  return combos.join(",  ");
}

void ShortcutsModel::updateBindings(Item &item) const {
  const auto id = item.id.toStdString();
  const auto bindings = bindingsFor(id);
  item.hasBinding = !bindings.empty();
  item.bindingsLabel = item.hasBinding ? labelForBindings(bindings) : QStringLiteral("Not bound");
  item.isModified = m_profileId >= 0 &&
                    !getInputService()->isDefaultBinding(m_profileId, m_controllerType, input::shortcutTarget(id));
}

void ShortcutsModel::rebuild() {
  beginResetModel();
  m_items.clear();

  auto actions = input::ShortcutRegistry::instance().listActions();
  std::erase_if(actions, [](const input::ShortcutAction &action) { return action.disabled; });
  std::sort(actions.begin(), actions.end(), [](const input::ShortcutAction &a, const input::ShortcutAction &b) {
    if (a.category != b.category) {
      return a.category < b.category;
    }
    return a.displayName < b.displayName;
  });

  for (const auto &action : actions) {
    Item item;
    item.id = QString::fromStdString(action.id);
    item.name = QString::fromStdString(action.displayName);
    item.category = QString::fromStdString(action.category);
    item.activation = static_cast<int>(action.activation);
    updateBindings(item);
    m_items.append(item);
  }
  endResetModel();
}

void ShortcutsModel::refreshRow(const QString &id) {
  const int row = indexOfId(id);
  if (row < 0) {
    return;
  }
  updateBindings(m_items[row]);
  emit dataChanged(index(row), index(row));
}

int ShortcutsModel::indexOfId(const QString &id) const {
  for (int i = 0; i < m_items.size(); ++i) {
    if (m_items[i].id == id) {
      return i;
    }
  }
  return -1;
}

int ShortcutsModel::rowCount(const QModelIndex &parent) const {
  if (parent.isValid()) {
    return 0;
  }
  return static_cast<int>(m_items.size());
}

QVariant ShortcutsModel::data(const QModelIndex &index, const int role) const {
  if (!index.isValid() || index.row() < 0 || index.row() >= m_items.size()) {
    return {};
  }
  const auto &item = m_items.at(index.row());
  switch (role) {
  case ShortcutIdRole:
    return item.id;
  case NameRole:
    return item.name;
  case CategoryRole:
    return item.category;
  case ActivationRole:
    return item.activation;
  case HasBindingRole:
    return item.hasBinding;
  case BindingsLabelRole:
    return item.bindingsLabel;
  case IsModifiedRole:
    return item.isModified;
  default:
    return {};
  }
}

QHash<int, QByteArray> ShortcutsModel::roleNames() const {
  return {
      {ShortcutIdRole, "shortcutId"}, {NameRole, "name"},
      {CategoryRole, "category"},     {ActivationRole, "activation"},
      {HasBindingRole, "hasBinding"}, {BindingsLabelRole, "bindingsLabel"},
      {IsModifiedRole, "isModified"},
  };
}

void ShortcutsModel::addBinding(const QString &shortcutId, QList<int> modifiers, const int input) {
  if (m_profileId < 0) {
    return;
  }
  input::InputSource source;
  source.type = m_isKeyboard ? input::SourceType::Key : input::SourceType::Button;
  source.code = input;
  for (const auto mod : modifiers) {
    source.modifiers.push_back(mod);
  }

  const auto id = shortcutId.toStdString();
  auto bindings = bindingsFor(id);
  bindings.push_back({.source = source});
  getInputService()->setBindings(m_profileId, m_controllerType, input::shortcutTarget(id), std::move(bindings));
  refreshRow(shortcutId);
}

void ShortcutsModel::clearBindings(const QString &shortcutId) {
  if (m_profileId < 0) {
    return;
  }
  getInputService()->setBindings(m_profileId, m_controllerType, input::shortcutTarget(shortcutId.toStdString()), {});
  refreshRow(shortcutId);
}

void ShortcutsModel::resetToDefault(const QString &shortcutId) {
  if (m_profileId < 0) {
    return;
  }
  getInputService()->resetBinding(m_profileId, m_controllerType, input::shortcutTarget(shortcutId.toStdString()));
  refreshRow(shortcutId);
}

QList<int> ShortcutsModel::modifierCandidates() const {
  QList<int> codes;
  if (m_isKeyboard) {
    using enum input::Key;
    for (const auto key : {LeftCtrl, LeftShift, LeftAlt, RightCtrl, RightShift, RightAlt}) {
      codes.append(static_cast<int>(key));
    }
    return codes;
  }

  for (const auto input : input::modifierCandidates()) {
    codes.append(static_cast<int>(input));
  }
  return codes;
}

int ShortcutsModel::keyFromNative(const quint32 nativeScanCode, const quint32 nativeVirtualKey) const {
  const auto key = input::keyFromNative(nativeScanCode, nativeVirtualKey);
  return key ? static_cast<int>(*key) : -1;
}

} // namespace firelight::gui

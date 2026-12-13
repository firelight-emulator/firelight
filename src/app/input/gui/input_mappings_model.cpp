
#include "input_mappings_model.hpp"

#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/key.hpp>
#include <firelight/platforms/platform_catalog.hpp>

namespace firelight::input {
InputMappingsModel::InputMappingsModel(QObject *parent)
    : QAbstractListModel(parent) {
  m_inputService = getInputService();
  refreshMappings();
}

int InputMappingsModel::rowCount(const QModelIndex &parent) const {
  return m_items.size();
}

QVariant InputMappingsModel::data(const QModelIndex &index, int role) const {
  if (role < Qt::UserRole || index.row() >= m_items.size()) {
    return QVariant{};
  }

  const auto &item = m_items.at(index.row());

  switch (role) {
  case Row:
    return index.row();
  case IsDefault:
    return item.isDefault;
  case OriginalInputName:
    return item.originalInputName;
  case MappedInputName:
    return item.mappedInputName;
  case HasConflict:
    return item.hasConflict;
  case ConflictingInputNames:
    return item.conflictingInputNames;
  case HasMapping:
    return item.source.has_value();
  default:
    return QVariant{};
  }
}

QHash<int, QByteArray> InputMappingsModel::roleNames() const {
  QHash<int, QByteArray> roles;
  roles[Row] = "row";
  roles[IsDefault] = "isDefault";
  roles[OriginalInputName] = "originalInputName";
  roles[MappedInputName] = "mappedInputName";
  roles[HasConflict] = "hasConflict";
  roles[ConflictingInputNames] = "conflictingInputNames";
  roles[HasMapping] = "hasMapping";
  return roles;
}

int InputMappingsModel::getProfileId() const { return m_profileId; }
void InputMappingsModel::setProfileId(const int profileId) {
  if (profileId == m_profileId) {
    return;
  }

  m_profileId = profileId;
  m_isKeyboard = m_inputService->isKeyboardProfile(m_profileId);
  emit profileIdChanged();
  refreshMappings();
}

int InputMappingsModel::getPlatformId() const { return m_platformId; }
void InputMappingsModel::setPlatformId(const int platformId) {
  if (platformId == m_platformId) {
    return;
  }

  m_platformId = platformId;
  emit platformIdChanged();
  refreshMappings();
}

int InputMappingsModel::getControllerTypeId() const {
  return m_controllerTypeId;
}

void InputMappingsModel::setControllerTypeId(const int controllerTypeId) {
  if (controllerTypeId == m_controllerTypeId) {
    return;
  }

  m_controllerTypeId = controllerTypeId;
  emit controllerTypeIdChanged();
  refreshMappings();
}

void InputMappingsModel::setMapping(const int row, const int mappedInput) {
  const auto type = controllerType();
  if (!type || row < 0 || row >= m_items.size()) {
    return;
  }

  Binding binding;
  binding.source = {.type = m_isKeyboard ? SourceType::Key : SourceType::Button, .code = mappedInput};
  m_inputService->setBindings(m_profileId, type->typeId, m_items[row].target, {binding});
  itemChanged(row);
}

void InputMappingsModel::setKeyMapping(const int row, const quint32 nativeScanCode, const quint32 nativeVirtualKey) {
  if (const auto key = input::keyFromNative(nativeScanCode, nativeVirtualKey)) {
    setMapping(row, static_cast<int>(*key));
  }
}

void InputMappingsModel::resetToDefault(const int row) {
  const auto type = controllerType();
  if (!type || row < 0 || row >= m_items.size()) {
    return;
  }

  m_inputService->resetBinding(m_profileId, type->typeId, m_items[row].target);
  itemChanged(row);
}

void InputMappingsModel::resetAllToDefault() {
  for (auto row = 0; row < m_items.size(); ++row) {
    resetToDefault(row);
  }
}

void InputMappingsModel::clearMapping(const int row) {
  const auto type = controllerType();
  if (!type || row < 0 || row >= m_items.size()) {
    return;
  }

  m_inputService->setBindings(m_profileId, type->typeId, m_items[row].target, {});
  itemChanged(row);
}

const platforms::ControllerType *InputMappingsModel::controllerType() const {
  if (m_profileId == -1 || m_platformId == -1 || m_controllerTypeId == -1) {
    return nullptr;
  }

  const auto platform = platforms::getPlatform(m_platformId);
  if (!platform) {
    return nullptr;
  }

  for (const auto &type : platform->controllerTypes) {
    if (static_cast<int>(type.id) == m_controllerTypeId) {
      return &type;
    }
  }
  return nullptr;
}

QString InputMappingsModel::sourceName(const InputSource &source) const {
  if (source.type == SourceType::Key) {
    return QString::fromStdString(input::keyLabel(static_cast<input::Key>(source.code)));
  }
  return QString::fromStdString(input::displayName(static_cast<GamepadInput>(source.code)));
}

void InputMappingsModel::loadItem(Item &item) const {
  const auto type = controllerType();
  if (!type) {
    return;
  }

  const auto bindings = m_inputService->getBindings(m_profileId, type->typeId, item.target);
  item.source = bindings.empty() ? std::nullopt : std::optional(bindings.front().source);
  item.mappedInputName = item.source ? sourceName(*item.source) : QString("Not mapped");
  item.isDefault = m_inputService->isDefaultBinding(m_profileId, type->typeId, item.target);
}

void InputMappingsModel::itemChanged(const int row) {
  loadItem(m_items[row]);
  checkForConflicts();
  emit dataChanged(index(row), index(row));
}

void InputMappingsModel::checkForConflicts() {
  for (auto i = 0; i < m_items.size(); ++i) {
    auto &item = m_items[i];
    const auto hadConflict = item.hasConflict;
    const auto previousNames = item.conflictingInputNames;

    item.hasConflict = false;
    item.conflictingInputNames.clear();
    for (const auto &other : m_items) {
      if (&item == &other || !item.source || !other.source) {
        continue;
      }
      if (item.source->type == other.source->type && item.source->code == other.source->code) {
        item.hasConflict = true;
        item.conflictingInputNames.append(other.originalInputName);
      }
    }

    if (item.hasConflict != hadConflict || item.conflictingInputNames != previousNames) {
      emit dataChanged(index(i), index(i), {HasConflict, ConflictingInputNames});
    }
  }
}

void InputMappingsModel::refreshMappings() {
  const auto type = controllerType();
  if (!type) {
    return;
  }

  beginResetModel();
  m_items.clear();

  const auto add = [this](const platforms::Control &control, const controls::Part part, const Sign sign,
                          const QString &label) {
    Item item;
    item.target = {control.id, part, sign};
    item.originalInputName = label;
    loadItem(item);
    m_items.append(item);
  };

  for (const auto &control : type->controls) {
    const auto label = QString::fromStdString(control.label);
    switch (control.kind) {
    case platforms::ControlKind::Button:
      add(control, controls::Part::Value, Sign::Positive, label);
      break;
    case platforms::ControlKind::Axis:
      add(control, controls::Part::Value, Sign::Negative, label + " -");
      add(control, controls::Part::Value, Sign::Positive, label + " +");
      break;
    case platforms::ControlKind::Stick:
      add(control, controls::Part::X, Sign::Negative, label + " Left");
      add(control, controls::Part::X, Sign::Positive, label + " Right");
      add(control, controls::Part::Y, Sign::Negative, label + " Up");
      add(control, controls::Part::Y, Sign::Positive, label + " Down");
      break;
    case platforms::ControlKind::Pointer:
    case platforms::ControlKind::Relative:
      break; // follows the mouse by default; not editable yet
    }
  }

  checkForConflicts();
  endResetModel();
}
} // namespace firelight::input
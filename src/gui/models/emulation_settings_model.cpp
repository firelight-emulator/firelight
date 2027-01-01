#include "emulation_settings_model.hpp"

#include <firelight/settings/settings_catalog.hpp>

#include <firelight/cores/platform_cores.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <algorithm>
#include <map>
#include <set>
#include <spdlog/spdlog.h>

namespace firelight::settings {
namespace {

const std::vector<std::string> kAppliedCommonKeys = {"picture-mode", "integer-scale", "aspect-ratio", "rewind-enabled"};

const std::vector<std::string> kMicrophoneKeys = {"microphone-enabled", "microphone-gain", "microphone-button-mode"};

const std::set<std::string> kNotWiredUpYet = {
    "gba-solar-sensor",
    "gba-solar-level",
    "transfer-pak-game",
};

QString toQString(const std::string &s) { return QString::fromStdString(s); }

} // namespace

EmulationSettingsModel::EmulationSettingsModel(QObject *parent) : QAbstractListModel(parent) {
  const auto refreshForPlatform = [this](const int platformId) {
    if (platformId == m_platformId) {
      refreshValues();
    }
  };
  const auto refreshForGame = [this](const std::string &contentHash) {
    if (!m_contentHash.isEmpty() && contentHash == m_contentHash.toStdString()) {
      refreshValues();
    }
  };

  auto &dispatcher = EventDispatcher::instance();
  m_platformSettingChangedConnection = dispatcher.subscribe<PlatformSettingChangedEvent>(
      [refreshForPlatform](const PlatformSettingChangedEvent &e) { refreshForPlatform(e.platformId); });
  m_platformSettingResetConnection = dispatcher.subscribe<PlatformSettingResetEvent>(
      [refreshForPlatform](const PlatformSettingResetEvent &e) { refreshForPlatform(e.platformId); });
  m_gameSettingChangedConnection = dispatcher.subscribe<GameSettingChangedEvent>(
      [refreshForGame](const GameSettingChangedEvent &e) { refreshForGame(e.contentHash); });
  m_gameSettingResetConnection = dispatcher.subscribe<GameSettingResetEvent>(
      [refreshForGame](const GameSettingResetEvent &e) { refreshForGame(e.contentHash); });
  m_globalSettingChangedConnection =
      dispatcher.subscribe<GlobalSettingChangedEvent>([this](const GlobalSettingChangedEvent &) { refreshValues(); });
  m_globalSettingResetConnection =
      dispatcher.subscribe<GlobalSettingResetEvent>([this](const GlobalSettingResetEvent &) { refreshValues(); });

  rebuildItems();
}

int EmulationSettingsModel::getPlatformId() const { return m_platformId; }

void EmulationSettingsModel::setPlatformId(const int platformId) {
  if (platformId == m_platformId) {
    return;
  }

  m_platformId = platformId;
  emit platformIdChanged();

  rebuildItems();
}

int EmulationSettingsModel::getLevel() const { return m_level; }

void EmulationSettingsModel::setLevel(const int level) {
  if (level != Game && level != Platform) {
    spdlog::warn("[EmulationSettingsModel] Ignoring unsupported level {}", level);
    return;
  }

  if (level == static_cast<int>(m_level)) {
    return;
  }

  m_level = static_cast<SettingsLevel>(level);
  emit levelChanged();

  refreshValues();
}

QString EmulationSettingsModel::getContentHash() const { return m_contentHash; }

void EmulationSettingsModel::setContentHash(const QString &contentHash) {
  if (contentHash == m_contentHash) {
    return;
  }

  m_contentHash = contentHash;
  emit contentHashChanged();

  refreshValues();
}

int EmulationSettingsModel::rowCount(const QModelIndex &parent) const {
  if (parent.isValid()) {
    return 0;
  }
  return static_cast<int>(m_items.size());
}

QVariant EmulationSettingsModel::data(const QModelIndex &index, const int role) const {
  if (!index.isValid() || index.row() >= m_items.size()) {
    return {};
  }

  const auto &item = m_items.at(index.row());
  switch (role) {
  case LabelRole:
    return item.label;
  case KeyRole:
    return item.key;
  case DescriptionRole:
    return item.description;
  case SectionRole:
    return item.section;
  case TypeRole:
    return item.type;
  case ValueRole:
    if (item.type == "toggle") {
      return item.value == item.trueValue;
    }

    if (item.type == "slider") {
      return item.value.toDouble();
    }

    return item.value;
  case OptionsRole:
    return QVariant::fromValue(item.options);
  case MinValueRole:
    return item.minValue;
  case MaxValueRole:
    return item.maxValue;
  case StepValueRole:
    return item.stepValue;
  case RequiresRestartRole:
    return item.requiresRestart;
  case OverriddenRole:
    return item.overridden;
  default:
    return {};
  }
}

QHash<int, QByteArray> EmulationSettingsModel::roleNames() const {
  return {{LabelRole, "label"},
          {KeyRole, "key"},
          {DescriptionRole, "description"},
          {SectionRole, "section"},
          {TypeRole, "type"},
          {ValueRole, "value"},
          {OptionsRole, "options"},
          {MinValueRole, "minValue"},
          {MaxValueRole, "maxValue"},
          {StepValueRole, "stepValue"},
          {RequiresRestartRole, "requiresRestart"},
          {OverriddenRole, "overridden"}};
}

Qt::ItemFlags EmulationSettingsModel::flags(const QModelIndex &index) const {
  return QAbstractListModel::flags(index) | Qt::ItemIsEditable;
}

bool EmulationSettingsModel::setData(const QModelIndex &index, const QVariant &value, const int role) {
  if (role != ValueRole || !index.isValid() || index.row() >= m_items.size() || !m_settingsService) {
    return false;
  }
  if (m_level == Game && m_contentHash.isEmpty()) {
    return false;
  }

  auto &item = m_items[index.row()];
  QString newValue;
  if (item.type == "toggle" && value.canConvert<bool>()) {
    newValue = value.toBool() ? item.trueValue : item.falseValue;
  } else if (item.type == "combobox" && value.canConvert<QString>()) {
    newValue = value.toString();
  } else if (item.type == "slider" && value.canConvert<double>()) {
    newValue = QString::number(std::clamp(value.toDouble(), item.minValue, item.maxValue));
  } else {
    return false;
  }

  if (item.overridden && newValue == item.value) {
    return true;
  }

  return m_settingsService->setValueAtLevel(m_level, m_contentHash.toStdString(), m_platformId, item.key.toStdString(),
                                            newValue.toStdString());
}

bool EmulationSettingsModel::resetValue(const int row) {
  if (row < 0 || row >= m_items.size() || !m_settingsService) {
    return false;
  }
  if (m_level == Game && m_contentHash.isEmpty()) {
    return false;
  }

  return m_settingsService->resetValueAtLevel(m_level, m_contentHash.toStdString(), m_platformId,
                                              m_items[row].key.toStdString());
}

std::optional<EmulationSettingsModel::Item> EmulationSettingsModel::itemFor(const SettingDefinition &definition) {
  if (kNotWiredUpYet.contains(definition.key)) {
    return std::nullopt;
  }

  Item item;
  item.label = toQString(definition.label);
  item.key = toQString(definition.key);
  item.description = toQString(definition.description.empty() ? definition.longDescription : definition.description);
  item.defaultValue = toQString(definition.defaultValue);
  item.requiresRestart = definition.requiresRestart;

  const auto &catalog = SettingsCatalog::instance();
  const auto *group = catalog.findGroupForSetting(definition.key);
  item.section = group ? toQString(group->label) : QStringLiteral("Other");

  if (definition.type == SettingType::BOOLEAN) {
    item.type = "toggle";
    item.trueValue = toQString(definition.trueStringValue);
    item.falseValue = toQString(definition.falseStringValue);
    return item;
  }

  const bool listWidget =
      definition.widget == "dropdown" || definition.widget == "segmented" || definition.widget == "radio";
  if (definition.type == SettingType::OPTIONS && listWidget && !definition.options.empty() &&
      !definition.libraryGameSource && !definition.audioDeviceSource) {
    item.type = "combobox";
    for (const auto &option : definition.options) {
      item.options.emplace_back(QVariantHash{{"label", toQString(option.label)}, {"value", toQString(option.value)}});
    }
    return item;
  }

  if (definition.type == SettingType::INTEGER && definition.widget == "slider") {
    item.type = "slider";
    item.minValue = definition.minValue;
    item.maxValue = definition.maxValue;
    item.stepValue = definition.stepValue;
    return item;
  }

  spdlog::debug("[EmulationSettingsModel] No in-game control for '{}' ({})", definition.key, definition.widget);
  return std::nullopt;
}

void EmulationSettingsModel::rebuildItems() {
  const auto &catalog = SettingsCatalog::instance();

  const auto coreName = coreNameForPlatform(m_platformId);
  auto commonKeys = kAppliedCommonKeys;
  if (const auto profile = libretro::inputProfileForCore(coreName); profile && profile->microphoneControl) {
    commonKeys.insert(commonKeys.end(), kMicrophoneKeys.begin(), kMicrophoneKeys.end());
  }

  std::vector<SettingDefinition> candidates;
  for (const auto &key : commonKeys) {
    if (const auto *definition = catalog.findByKey(key)) {
      candidates.push_back(*definition);
    } else {
      spdlog::warn("[EmulationSettingsModel] '{}' is not in the catalog", key);
    }
  }

  if (!coreName.empty()) {
    const auto &coreSettings = catalog.coreSpecificSettings(coreName);
    candidates.insert(candidates.end(), coreSettings.begin(), coreSettings.end());
  }

  std::map<std::string, Item> byKey;
  for (const auto &definition : candidates) {
    if (auto item = itemFor(definition)) {
      byKey.emplace(definition.key, std::move(*item));
    }
  }

  std::vector<const SettingsGroup *> groups;
  std::set<std::string> seenGroups;
  const auto addGroup = [&](const SettingsGroup *group) {
    if (group && seenGroups.insert(group->id).second) {
      groups.push_back(group);
    }
  };
  for (const auto &page : catalog.pages()) {
    for (const auto &groupId : page.groupIds) {
      addGroup(catalog.findGroup(groupId));
    }
  }
  for (const auto &group : catalog.groups()) {
    addGroup(&group);
  }

  QVector<Item> items;
  for (const auto *group : groups) {
    for (const auto &key : group->settingKeys) {
      if (const auto it = byKey.find(key); it != byKey.end()) {
        items.push_back(std::move(it->second));
        byKey.erase(it);
      }
    }
  }
  for (const auto &definition : candidates) {
    if (const auto it = byKey.find(definition.key); it != byKey.end()) {
      items.push_back(std::move(it->second));
      byKey.erase(it);
    }
  }

  beginResetModel();
  m_items = std::move(items);
  for (auto &item : m_items) {
    resolve(item);
  }
  endResetModel();
}

void EmulationSettingsModel::refreshValues() {
  for (auto i = 0; i < m_items.size(); ++i) {
    if (resolve(m_items[i])) {
      emit dataChanged(index(i), index(i), {ValueRole, OverriddenRole});
    }
  }
}

bool EmulationSettingsModel::resolve(Item &item) const {
  auto value = item.defaultValue;
  auto overridden = false;

  const auto key = item.key.toStdString();
  const auto contentHash = m_contentHash.toStdString();
  if (m_settingsService) {
    for (auto level = static_cast<int>(m_level); level <= Global; ++level) {
      if (level == Game && contentHash.empty()) {
        continue;
      }
      if (const auto stored =
              m_settingsService->getValueAtLevel(static_cast<SettingsLevel>(level), contentHash, m_platformId, key)) {
        value = toQString(*stored);
        overridden = level == static_cast<int>(m_level);
        break;
      }
    }
  }

  const auto changed = value != item.value || overridden != item.overridden;
  item.value = value;
  item.overridden = overridden;
  return changed;
}
} // namespace firelight::settings

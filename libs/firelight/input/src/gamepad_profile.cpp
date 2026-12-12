#include <firelight/input/default_bindings.hpp>
#include <firelight/input/gamepad_profile.hpp>

namespace firelight::input {

GamepadProfile::GamepadProfile(const int id) : m_id(id) {}

int GamepadProfile::getId() const { return m_id; }

std::string GamepadProfile::getName() const { return m_name; }

bool GamepadProfile::isKeyboardProfile() const { return m_isKeyboardProfile; }

void GamepadProfile::setIsKeyboardProfile(const bool isKeyboardProfile) {
  std::lock_guard lock(m_bindingsMutex);
  m_isKeyboardProfile = isKeyboardProfile;
  m_effective.clear();
}

bool GamepadProfile::isBuiltin() const { return m_builtin; }

void GamepadProfile::setBuiltin(const bool builtin) { m_builtin = builtin; }

int GamepadProfile::getBasedOnType() const { return m_basedOnType; }

void GamepadProfile::setBasedOnType(const int type) { m_basedOnType = type; }

std::string GamepadProfile::getPresetId() const { return m_presetId; }

void GamepadProfile::setPresetId(std::string presetId) { m_presetId = std::move(presetId); }

std::string GamepadProfile::getIcon() const { return m_icon; }

void GamepadProfile::setIcon(const std::string &icon) { m_icon = icon; }

void GamepadProfile::setName(const std::string &name) { m_name = name; }

void GamepadProfile::setShortcutMapping(std::shared_ptr<ShortcutMapping> mapping) {
  m_shortcutMapping = std::move(mapping);
}

std::shared_ptr<ShortcutMapping> GamepadProfile::getShortcutMapping() const { return m_shortcutMapping; }

const AnalogSettings &GamepadProfile::getDefaultAnalogSettings() const { return m_defaultAnalogSettings; }

void GamepadProfile::setDefaultAnalogSettings(const AnalogSettings &settings) { m_defaultAnalogSettings = settings; }

BindingSet GamepadProfile::getOverrides(const platforms::ControllerTypeId &type) const {
  std::lock_guard lock(m_bindingsMutex);
  const auto it = m_overrides.find(type);
  return it == m_overrides.end() ? BindingSet{} : it->second;
}

std::map<platforms::ControllerTypeId, BindingSet> GamepadProfile::getAllOverrides() const {
  std::lock_guard lock(m_bindingsMutex);
  return m_overrides;
}

void GamepadProfile::setBindings(const platforms::ControllerTypeId &type, const BindTarget &target,
                                 std::vector<Binding> bindings) {
  {
    std::lock_guard lock(m_bindingsMutex);
    m_overrides[type][target] = std::move(bindings);
  }
  changed(type);
}

void GamepadProfile::resetBinding(const platforms::ControllerTypeId &type, const BindTarget &target) {
  {
    std::lock_guard lock(m_bindingsMutex);
    const auto it = m_overrides.find(type);
    if (it == m_overrides.end() || !it->second.erase(target)) {
      return;
    }
    if (it->second.empty()) {
      m_overrides.erase(it);
    }
  }
  changed(type);
}

void GamepadProfile::setOverrides(const platforms::ControllerTypeId &type, BindingSet overrides) {
  {
    std::lock_guard lock(m_bindingsMutex);
    if (overrides.empty()) {
      m_overrides.erase(type);
    } else {
      m_overrides[type] = std::move(overrides);
    }
  }
  changed(type);
}

std::shared_ptr<const BindingSet> GamepadProfile::effectiveBindings(const platforms::ControllerTypeId &type) const {
  std::lock_guard lock(m_bindingsMutex);
  if (const auto it = m_effective.find(type); it != m_effective.end()) {
    return it->second;
  }

  auto set = defaultBindings(type, m_isKeyboardProfile ? DeviceType::Keyboard : DeviceType::Gamepad);
  if (const auto it = m_overrides.find(type); it != m_overrides.end()) {
    for (const auto &[target, bindings] : it->second) {
      set[target] = bindings;
    }
  }

  auto shared = std::make_shared<const BindingSet>(std::move(set));
  m_effective[type] = shared;
  return shared;
}

void GamepadProfile::setBindingsSync(std::function<void(const platforms::ControllerTypeId &, const BindingSet &)> sync) {
  std::lock_guard lock(m_bindingsMutex);
  m_bindingsSync = std::move(sync);
}

void GamepadProfile::changed(const platforms::ControllerTypeId &type) {
  BindingSet overrides;
  std::function<void(const platforms::ControllerTypeId &, const BindingSet &)> sync;
  {
    std::lock_guard lock(m_bindingsMutex);
    m_effective.erase(type);
    if (const auto it = m_overrides.find(type); it != m_overrides.end()) {
      overrides = it->second;
    }
    sync = m_bindingsSync;
  }

  if (sync) {
    sync(type, overrides);
  }
}

} // namespace firelight::input

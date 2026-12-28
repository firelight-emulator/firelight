#include <firelight/input/default_bindings.hpp>
#include <firelight/input/gamepad_profile.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <ranges>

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

std::string GamepadProfile::getIcon() const { return m_icon; }

void GamepadProfile::setIcon(const std::string &icon) { m_icon = icon; }

void GamepadProfile::setName(const std::string &name) { m_name = name; }

AnalogSettings GamepadProfile::getDefaultAnalogSettings() const {
  std::lock_guard lock(m_bindingsMutex);
  return m_defaultAnalogSettings;
}

void GamepadProfile::setDefaultAnalogSettings(const AnalogSettings &settings) {
  std::lock_guard lock(m_bindingsMutex);
  m_defaultAnalogSettings = settings;
}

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

std::shared_ptr<const BindingSet> GamepadProfile::effectiveBindings(const platforms::ControllerTypeId &type,
                                                                   const std::string &game) const {
  std::lock_guard lock(m_bindingsMutex);
  const auto key = std::make_pair(game, type);
  if (const auto it = m_effective.find(key); it != m_effective.end()) {
    return it->second;
  }

  const auto device = m_isKeyboardProfile ? DeviceType::Keyboard : DeviceType::Gamepad;
  auto set = defaultBindings(type, device);
  for (const auto &[id, sources] : ShortcutRegistry::instance().defaultsFor(device)) {
    for (const auto &source : sources) {
      set[shortcutTarget(id)].push_back({.source = source});
    }
  }

  const auto apply = [&](const std::map<platforms::ControllerTypeId, BindingSet> &overrides,
                         const platforms::ControllerTypeId &from) {
    if (const auto it = overrides.find(from); it != overrides.end()) {
      for (const auto &[target, bindings] : it->second) {
        set[target] = bindings;
      }
    }
  };

  if (m_globalShortcuts) {
    apply(m_globalShortcuts->getAllOverrides(), ANY_CONTROLLER);
  }
  apply(m_overrides, ANY_CONTROLLER);
  apply(m_overrides, type);
  if (const auto it = game.empty() ? m_gameOverrides.end() : m_gameOverrides.find(game);
      it != m_gameOverrides.end()) {
    apply(it->second, type);
  }

  auto shared = std::make_shared<const BindingSet>(std::move(set));
  m_effective[key] = shared;
  return shared;
}

void GamepadProfile::setGlobalShortcuts(std::shared_ptr<const GamepadProfile> profile) {
  std::lock_guard lock(m_bindingsMutex);
  m_globalShortcuts = std::move(profile);
  m_effective.clear();
}

void GamepadProfile::globalShortcutsChanged() {
  std::lock_guard lock(m_bindingsMutex);
  m_effective.clear();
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
    // Every game's bindings for this type sit on top of the profile's, so they all go
    std::erase_if(m_effective, [&](const auto &entry) { return type == ANY_CONTROLLER || entry.first.second == type; });
    if (const auto it = m_overrides.find(type); it != m_overrides.end()) {
      overrides = it->second;
    }
    sync = m_bindingsSync;
  }

  if (sync) {
    sync(type, overrides);
  }
}

void GamepadProfile::gameChanged(const std::string &game, const platforms::ControllerTypeId &type) {
  BindingSet overrides;
  std::function<void(const std::string &, const platforms::ControllerTypeId &, const BindingSet &)> sync;
  {
    std::lock_guard lock(m_bindingsMutex);
    m_effective.erase({game, type});
    if (const auto it = m_gameOverrides.find(game); it != m_gameOverrides.end()) {
      if (const auto typeIt = it->second.find(type); typeIt != it->second.end()) {
        overrides = typeIt->second;
      }
    }
    sync = m_gameBindingsSync;
  }

  if (sync) {
    sync(game, type, overrides);
  }
}

BindingSet GamepadProfile::getGameOverrides(const std::string &game, const platforms::ControllerTypeId &type) const {
  std::lock_guard lock(m_bindingsMutex);
  const auto it = m_gameOverrides.find(game);
  if (it == m_gameOverrides.end()) {
    return {};
  }
  const auto typeIt = it->second.find(type);
  return typeIt == it->second.end() ? BindingSet{} : typeIt->second;
}

GamepadProfile::GameOverrides GamepadProfile::getAllGameOverrides() const {
  std::lock_guard lock(m_bindingsMutex);
  return m_gameOverrides;
}

std::vector<std::string> GamepadProfile::gamesWithOverrides() const {
  std::lock_guard lock(m_bindingsMutex);
  std::vector<std::string> games;
  for (const auto &game : m_gameOverrides | std::views::keys) {
    games.push_back(game);
  }
  return games;
}

void GamepadProfile::setGameBindings(const std::string &game, const platforms::ControllerTypeId &type,
                                     const BindTarget &target, std::vector<Binding> bindings) {
  {
    std::lock_guard lock(m_bindingsMutex);
    m_gameOverrides[game][type][target] = std::move(bindings);
  }
  gameChanged(game, type);
}

void GamepadProfile::resetGameBinding(const std::string &game, const platforms::ControllerTypeId &type,
                                      const BindTarget &target) {
  {
    std::lock_guard lock(m_bindingsMutex);
    const auto gameIt = m_gameOverrides.find(game);
    if (gameIt == m_gameOverrides.end()) {
      return;
    }
    const auto typeIt = gameIt->second.find(type);
    if (typeIt == gameIt->second.end() || !typeIt->second.erase(target)) {
      return;
    }
    if (typeIt->second.empty()) {
      gameIt->second.erase(typeIt);
    }
    if (gameIt->second.empty()) {
      m_gameOverrides.erase(gameIt);
    }
  }
  gameChanged(game, type);
}

void GamepadProfile::setGameOverrides(const std::string &game, const platforms::ControllerTypeId &type,
                                      BindingSet overrides) {
  {
    std::lock_guard lock(m_bindingsMutex);
    if (!overrides.empty()) {
      m_gameOverrides[game][type] = std::move(overrides);
    } else if (const auto it = m_gameOverrides.find(game); it != m_gameOverrides.end()) {
      it->second.erase(type);
      if (it->second.empty()) {
        m_gameOverrides.erase(it);
      }
    }
  }
  gameChanged(game, type);
}

void GamepadProfile::setGameBindingsSync(
    std::function<void(const std::string &, const platforms::ControllerTypeId &, const BindingSet &)> sync) {
  std::lock_guard lock(m_bindingsMutex);
  m_gameBindingsSync = std::move(sync);
}

} // namespace firelight::input

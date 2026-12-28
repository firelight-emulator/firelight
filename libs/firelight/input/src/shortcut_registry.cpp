#include <firelight/input/default_bindings.hpp>
#include <firelight/input/key.hpp>
#include <firelight/input/shortcut_registry.hpp>

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>
#include <spdlog/spdlog.h>

namespace firelight::input {

namespace {
std::optional<ActivationType> activationFromName(const std::string &name) {
  if (name == "press") {
    return ActivationType::Press;
  }
  if (name == "hold") {
    return ActivationType::Hold;
  }
  return std::nullopt;
}

std::optional<int> scopeFromName(const std::string &name) {
  if (name == "in-game") {
    return ScopeInGame;
  }
  if (name == "in-menu") {
    return ScopeInMenu;
  }
  if (name == "always") {
    return ScopeAlways;
  }
  return std::nullopt;
}

std::optional<DeviceType> deviceFromName(const std::string &name) {
  if (name == "gamepad") {
    return DeviceType::Gamepad;
  }
  if (name == "keyboard") {
    return DeviceType::Keyboard;
  }
  return std::nullopt;
}

const char *deviceName(const DeviceType device) { return device == DeviceType::Keyboard ? "keyboard" : "gamepad"; }
} // namespace

std::optional<InputSource> parseInputSource(const std::string_view text, const DeviceType device) {
  if (text.empty()) {
    return std::nullopt;
  }

  std::vector<std::string> parts;
  size_t start = 0;
  while (start <= text.size()) {
    const auto plus = text.find('+', start);
    const auto end = plus == std::string_view::npos ? text.size() : plus;
    parts.emplace_back(text.substr(start, end - start));
    if (plus == std::string_view::npos) {
      break;
    }
    start = plus + 1;
  }

  const auto resolve = [device](const std::string &name) -> std::optional<int> {
    if (device == DeviceType::Keyboard) {
      const auto key = keyFromName(name);
      return key ? std::optional(static_cast<int>(*key)) : std::nullopt;
    }
    const auto input = gamepadInputFromName(name);
    return input ? std::optional(static_cast<int>(*input)) : std::nullopt;
  };

  InputSource source;
  source.type = device == DeviceType::Keyboard ? SourceType::Key : SourceType::Button;

  for (size_t i = 0; i < parts.size(); ++i) {
    const auto code = resolve(parts[i]);
    if (!code) {
      return std::nullopt;
    }
    if (i + 1 == parts.size()) {
      source.code = *code;
    } else {
      source.modifiers.push_back(*code);
    }
  }
  return source;
}

ShortcutRegistry &ShortcutRegistry::instance() {
  static ShortcutRegistry registry;
  return registry;
}

bool ShortcutRegistry::loadFromFile(const std::string &path) {
  std::ifstream file(path);
  if (!file.is_open()) {
    spdlog::error("Couldn't open the shortcut catalog at {}", path);
    return false;
  }
  return loadFromString(std::string(std::istreambuf_iterator(file), {}));
}

bool ShortcutRegistry::loadFromString(const std::string &json) {
  nlohmann::json parsed = nlohmann::json::parse(json, nullptr, false);
  if (parsed.is_discarded() || !parsed.is_object()) {
    spdlog::error("The shortcut catalog isn't valid JSON");
    return false;
  }

  clear();

  for (const auto &entry : parsed.value("actions", nlohmann::json::array())) {
    ShortcutAction action;
    action.id = entry.value("id", "");
    action.displayName = entry.value("label", "");
    action.category = entry.value("category", "");

    const auto activation = activationFromName(entry.value("activation", "press"));
    if (!activation) {
      spdlog::error("Shortcut '{}' has an unknown activation '{}'", action.id, entry.value("activation", ""));
      return false;
    }
    action.activation = *activation;

    const auto scope = scopeFromName(entry.value("scope", "in-game"));
    if (!scope) {
      spdlog::error("Shortcut '{}' has an unknown scope '{}'", action.id, entry.value("scope", ""));
      return false;
    }
    action.scope = *scope;
    action.disabled = entry.value("disabled", false);

    if (action.id.empty()) {
      spdlog::error("A shortcut action is missing its id");
      return false;
    }
    m_actions[action.id] = action;
  }

  const auto defaults = parsed.value("defaults", nlohmann::json::object());
  for (const auto &deviceKey : {"gamepad", "keyboard"}) {
    if (!defaults.contains(deviceKey)) {
      continue;
    }
    const auto device = *deviceFromName(deviceKey);

    for (const auto &[id, sources] : defaults.at(deviceKey).items()) {
      auto &target = m_defaults[device][id];
      for (const auto &source : sources) {
        const auto text = source.get<std::string>();
        const auto input = parseInputSource(text, device);
        if (!input) {
          spdlog::error("The default for '{}' is '{}', which isn't an input a {} has", id, text, deviceKey);
          return false;
        }
        target.push_back(*input);
      }
    }
  }

  return true;
}

std::vector<std::string> ShortcutRegistry::validate() const {
  std::vector<std::string> problems;

  if (m_actions.empty()) {
    problems.emplace_back("the catalog declares no actions");
  }

  if (m_defaults.empty()) {
    problems.emplace_back("the catalog declares no defaults, so nothing is bound");
  }

  for (const auto &[device, byId] : m_defaults) {
    for (const auto &[id, sources] : byId) {
      if (!m_actions.contains(id)) {
        problems.push_back("there's a default for '" + id + "', which isn't a declared action");
      }

      for (const auto &source : sources) {
        if (device != DeviceType::Keyboard) {
          continue;
        }
        const auto isGameplayKey = [](const int code) {
          return std::ranges::any_of(defaultKeys(),
                                     [code](const auto &entry) { return static_cast<int>(entry.second) == code; });
        };
        if (isGameplayKey(source.code)) {
          problems.push_back("the default for '" + id + "' is a key the keyboard already uses for gameplay");
        }
      }
    }
  }
  return problems;
}

void ShortcutRegistry::registerAction(const ShortcutAction &action) { m_actions[action.id] = action; }

const ShortcutAction *ShortcutRegistry::getAction(const ShortcutId &id) const {
  const auto it = m_actions.find(id);
  return it == m_actions.end() ? nullptr : &it->second;
}

std::vector<ShortcutAction> ShortcutRegistry::listActions() const {
  std::vector<ShortcutAction> result;
  result.reserve(m_actions.size());
  for (const auto &[id, action] : m_actions) {
    result.push_back(action);
  }
  return result;
}

const ShortcutDefaults &ShortcutRegistry::defaultsFor(const DeviceType device) const {
  static const ShortcutDefaults EMPTY;
  const auto it = m_defaults.find(device);
  return it == m_defaults.end() ? EMPTY : it->second;
}

void ShortcutRegistry::clear() {
  m_actions.clear();
  m_defaults.clear();
}

} // namespace firelight::input

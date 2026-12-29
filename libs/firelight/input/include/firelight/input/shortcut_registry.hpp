#pragma once
#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace firelight::input {

using ShortcutDefaults = std::map<ShortcutId, std::vector<InputSource>>;

class ShortcutRegistry {
public:
  static ShortcutRegistry &instance();

  bool loadFromFile(const std::string &path);
  bool loadFromString(const std::string &json);

  [[nodiscard]] std::vector<std::string> validate() const;

  void registerAction(const ShortcutAction &action);
  [[nodiscard]] const ShortcutAction *getAction(const ShortcutId &id) const;
  [[nodiscard]] std::vector<ShortcutAction> listActions() const;

  [[nodiscard]] const ShortcutDefaults &defaultsFor(DeviceType device) const;

  void clear();

private:
  std::map<ShortcutId, ShortcutAction> m_actions;
  std::map<DeviceType, ShortcutDefaults> m_defaults;
};

std::optional<InputSource> parseInputSource(std::string_view text, DeviceType device);

} // namespace firelight::input

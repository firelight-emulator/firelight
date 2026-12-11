#pragma once
#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/shortcut_action.hpp>

#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace firelight::input {

struct ShortcutPreset {
  std::string id;
  std::string label;
  std::map<DeviceType, std::map<ShortcutId, std::vector<InputSource>>> bindings;

  [[nodiscard]] bool appliesTo(DeviceType device) const;

  [[nodiscard]] const std::vector<InputSource> &sourcesFor(DeviceType device, const ShortcutId &id) const;
};

class ShortcutRegistry {
public:
  static ShortcutRegistry &instance();

  bool loadFromFile(const std::string &path);
  bool loadFromString(const std::string &json);

  [[nodiscard]] std::vector<std::string> validate() const;

  void registerAction(const ShortcutAction &action);
  [[nodiscard]] const ShortcutAction *getAction(const ShortcutId &id) const;
  [[nodiscard]] std::vector<ShortcutAction> listActions() const;

  [[nodiscard]] const std::vector<ShortcutPreset> &presets() const;
  [[nodiscard]] const ShortcutPreset *findPreset(const std::string &id) const;
  [[nodiscard]] const std::string &defaultPresetId() const;

  void clear();

private:
  std::map<ShortcutId, ShortcutAction> m_actions;
  std::vector<ShortcutPreset> m_presets;
  std::string m_defaultPresetId;
};

std::optional<InputSource> parseInputSource(std::string_view text, DeviceType device);

} // namespace firelight::input

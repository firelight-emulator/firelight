#pragma once
#include <firelight/input/analog_settings.hpp>
#include <firelight/input/binding.hpp>
#include <firelight/input/shortcut_mapping.hpp>
#include <firelight/platforms/controller_type.hpp>

#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace firelight::input {

class GamepadProfile {
public:
  explicit GamepadProfile(int id);

  [[nodiscard]] int getId() const;
  [[nodiscard]] std::string getName() const;

  bool isKeyboardProfile() const;
  void setIsKeyboardProfile(bool isKeyboardProfile);

  [[nodiscard]] bool isBuiltin() const;
  void setBuiltin(bool builtin);

  [[nodiscard]] int getBasedOnType() const;
  void setBasedOnType(int type);

  [[nodiscard]] std::string getPresetId() const;
  void setPresetId(std::string presetId);

  [[nodiscard]] std::string getIcon() const;
  void setIcon(const std::string &icon);

  void setName(const std::string &name);

  [[nodiscard]] BindingSet getOverrides(const platforms::ControllerTypeId &type) const;
  [[nodiscard]] std::map<platforms::ControllerTypeId, BindingSet> getAllOverrides() const;

  void setBindings(const platforms::ControllerTypeId &type, const BindTarget &target, std::vector<Binding> bindings);

  void resetBinding(const platforms::ControllerTypeId &type, const BindTarget &target);

  void setOverrides(const platforms::ControllerTypeId &type, BindingSet overrides);

  using GameOverrides = std::map<std::string, std::map<platforms::ControllerTypeId, BindingSet>>;

  [[nodiscard]] BindingSet getGameOverrides(const std::string &game, const platforms::ControllerTypeId &type) const;
  [[nodiscard]] GameOverrides getAllGameOverrides() const;

  [[nodiscard]] std::vector<std::string> gamesWithOverrides() const;

  void setGameBindings(const std::string &game, const platforms::ControllerTypeId &type, const BindTarget &target,
                       std::vector<Binding> bindings);

  void resetGameBinding(const std::string &game, const platforms::ControllerTypeId &type, const BindTarget &target);

  void setGameOverrides(const std::string &game, const platforms::ControllerTypeId &type, BindingSet overrides);

  [[nodiscard]] std::shared_ptr<const BindingSet> effectiveBindings(const platforms::ControllerTypeId &type,
                                                                    const std::string &game = {}) const;

  void setBindingsSync(std::function<void(const platforms::ControllerTypeId &, const BindingSet &)> sync);

  void setGameBindingsSync(
      std::function<void(const std::string &, const platforms::ControllerTypeId &, const BindingSet &)> sync);

  void setShortcutMapping(std::shared_ptr<ShortcutMapping> mapping);

  [[nodiscard]] std::shared_ptr<ShortcutMapping> getShortcutMapping() const;

  [[nodiscard]] const AnalogSettings &getDefaultAnalogSettings() const;
  void setDefaultAnalogSettings(const AnalogSettings &settings);


private:
  int m_id = -1;
  std::string m_name;

  void changed(const platforms::ControllerTypeId &type);
  void gameChanged(const std::string &game, const platforms::ControllerTypeId &type);

  mutable std::mutex m_bindingsMutex;
  std::map<platforms::ControllerTypeId, BindingSet> m_overrides;
  GameOverrides m_gameOverrides;
  mutable std::map<std::pair<std::string, platforms::ControllerTypeId>, std::shared_ptr<const BindingSet>> m_effective;
  std::function<void(const platforms::ControllerTypeId &, const BindingSet &)> m_bindingsSync;
  std::function<void(const std::string &, const platforms::ControllerTypeId &, const BindingSet &)> m_gameBindingsSync;
  std::shared_ptr<ShortcutMapping> m_shortcutMapping;
  AnalogSettings m_defaultAnalogSettings;

  bool m_isKeyboardProfile = false;
  bool m_builtin = false;
  int m_basedOnType = -1;
  std::string m_icon;
  std::string m_presetId;
};

} // namespace firelight::input

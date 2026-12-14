#pragma once

#include <firelight/event_dispatcher.hpp>
#include <firelight/input/input_service.hpp>
#include <firelight/settings/settings_service.hpp>

#include <map>
#include <mutex>
#include <string>

namespace firelight::input {

class ControllerSettingsApplier {
public:
  ControllerSettingsApplier(InputService &inputService, settings::SettingsService &settingsService);

  ControllerSettingsApplier(const ControllerSettingsApplier &) = delete;
  ControllerSettingsApplier &operator=(const ControllerSettingsApplier &) = delete;

private:
  void refresh();

  InputService &m_inputService;
  settings::SettingsService &m_settingsService;
  std::string m_rumbleStrengthDefault;

  std::mutex m_mutex;
  std::string m_contentHash;
  std::map<int, int> m_sentPercentByProfileId;

  ScopedConnection m_settingChangedConnection;
  ScopedConnection m_settingResetConnection;
  ScopedConnection m_gamepadConnectedConnection;
  ScopedConnection m_emulationStartedConnection;
  ScopedConnection m_emulationStoppedConnection;
};

} // namespace firelight::input

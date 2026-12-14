#pragma once

#include <firelight/input/input_service.hpp>
#include <firelight/settings/setting_watcher.hpp>
#include <firelight/settings/settings_service.hpp>

namespace firelight::input {

/// Keeps the input service in step with the global input settings
class InputSettingsApplier {
public:
  InputSettingsApplier(InputService &inputService, settings::SettingsService &settingsService);

private:
  InputService &m_inputService;
  settings::SettingWatcher m_prioritizeControllerOverKeyboard;
};

} // namespace firelight::input

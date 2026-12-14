#include "input_settings_applier.hpp"

namespace firelight::input {

InputSettingsApplier::InputSettingsApplier(InputService &inputService, settings::SettingsService &settingsService)
    : m_inputService(inputService),
      m_prioritizeControllerOverKeyboard(
          settingsService, "prioritize-controller-over-keyboard",
          [this](const std::string &value) { m_inputService.setPreferGamepadOverKeyboard(value == "true"); }) {}

} // namespace firelight::input

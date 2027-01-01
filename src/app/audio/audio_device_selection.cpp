#include "audio_device_selection.hpp"

#include "audio_settings.hpp"

#include <QMediaDevices>
#include <spdlog/spdlog.h>

namespace firelight::audio {

QAudioDevice selectOutputDevice(settings::SettingsService &settingsService) {
  const auto chosen = settingsService.getGlobalValue(OUTPUT_DEVICE_KEY).value_or("");

  if (!chosen.empty()) {
    const auto description = QString::fromStdString(chosen);

    for (const auto &device : QMediaDevices::audioOutputs()) {
      if (device.description() == description) {
        return device;
      }
    }

    spdlog::warn("Audio output '{}' not found; using the system default", chosen);
  }

  return QMediaDevices::defaultAudioOutput();
}

QAudioDevice selectInputDevice(settings::SettingsService &settingsService) {
  const auto chosen = settingsService.getGlobalValue(INPUT_DEVICE_KEY).value_or("");

  if (!chosen.empty()) {
    const auto description = QString::fromStdString(chosen);

    for (const auto &device : QMediaDevices::audioInputs()) {
      if (device.description() == description) {
        return device;
      }
    }

    spdlog::warn("Audio input '{}' not found; using the system default", chosen);
  }

  return QMediaDevices::defaultAudioInput();
}

} // namespace firelight::audio

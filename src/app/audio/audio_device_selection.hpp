#pragma once

#include <firelight/settings/settings_service.hpp>

#include <QAudioDevice>

namespace firelight::audio {

[[nodiscard]] QAudioDevice selectOutputDevice(settings::SettingsService &settingsService);

} // namespace firelight::audio

#pragma once

namespace firelight::audio {

// Which output to play through; "" means the system default
inline constexpr auto OUTPUT_DEVICE_KEY = "audio-output-device";

inline constexpr auto INPUT_DEVICE_KEY = "audio-input-device";

inline constexpr auto MUTED_KEY = "audio-muted";

inline constexpr auto LATENCY_KEY = "audio-latency";

inline constexpr int DEFAULT_LATENCY_MS = 64;
inline constexpr int MIN_LATENCY_MS = 32;
inline constexpr int MAX_LATENCY_MS = 256;

inline constexpr double PRIMING_FILL_FRACTION = 0.75;

inline constexpr auto VOLUME_KEY = "master-volume";

inline constexpr auto UI_SOUND_VOLUME_KEY = "ui-sfx-master-volume";

} // namespace firelight::audio

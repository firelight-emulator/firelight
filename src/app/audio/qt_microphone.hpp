#pragma once

#include "audio/microphone_stream.hpp"

#include <firelight/audio/microphone_sound.hpp>
#include <firelight/libretro/audio_input_provider.hpp>

#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>

namespace firelight::audio {

enum class MicrophoneButtonMode { Hold, Toggle, Always };

[[nodiscard]] MicrophoneButtonMode microphoneButtonModeFrom(const std::string &value);

struct MicrophoneSettings {
  bool enabled = true;
  int gainPercent = 100;
  MicrophoneButtonMode buttonMode = MicrophoneButtonMode::Hold;
};

class QtMicrophone final : public firelight::libretro::IAudioInputProvider {
public:
  explicit QtMicrophone(std::shared_ptr<IMicrophoneStream> stream = makeMicrophoneStream());
  ~QtMicrophone() override;

  retro_microphone_t *openMicrophone(const retro_microphone_params_t *params) override;
  void closeMicrophone(retro_microphone_t *microphone) override;
  bool getMicrophoneParameters(const retro_microphone_t *microphone, retro_microphone_params_t *params) override;
  bool setMicrophoneState(retro_microphone_t *microphone, bool state) override;
  bool getMicrophoneState(const retro_microphone_t *microphone) override;
  int readMicrophone(retro_microphone_t *microphone, int16_t *samples, size_t num_samples) override;

  void applySettings(const MicrophoneSettings &settings);
  void setPaused(bool paused);

  std::optional<bool> setButtonHeld(bool held);
  void setSoundHeld(MicrophoneSound sound, bool held);

private:
  void updateRecording();
  void readRecording(int16_t *samples, size_t count);

  std::shared_ptr<IMicrophoneStream> m_stream;

  std::mutex m_mutex;
  std::unique_ptr<retro_microphone> m_mic;
  std::shared_ptr<PcmRing> m_recording;
  MicrophoneSettings m_settings;
  bool m_paused = false;
  bool m_buttonHeld = false;
  bool m_toggledOn = false;
  std::set<MicrophoneSound> m_heldSounds;
};

} // namespace firelight::audio

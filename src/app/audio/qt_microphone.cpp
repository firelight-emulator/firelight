#include "audio/qt_microphone.hpp"

#include <algorithm>
#include <cstdint>
#include <limits>

namespace {
constexpr unsigned PREFERRED_RATE = 44100;
constexpr size_t RING_SECONDS = 1;
constexpr size_t MAX_DELAY_MS = 100;
} // namespace

struct retro_microphone {
  unsigned rate;
  firelight::audio::MicrophoneSoundGenerator sounds{rate};
  bool active = false;
};

namespace firelight::audio {

MicrophoneButtonMode microphoneButtonModeFrom(const std::string &value) {
  if (value == "toggle") {
    return MicrophoneButtonMode::Toggle;
  }

  return value == "always" ? MicrophoneButtonMode::Always : MicrophoneButtonMode::Hold;
}

QtMicrophone::QtMicrophone(std::shared_ptr<IMicrophoneStream> stream) : m_stream(std::move(stream)) {}

QtMicrophone::~QtMicrophone() { m_stream->stop(); }

retro_microphone_t *QtMicrophone::openMicrophone(const retro_microphone_params_t *params) {
  std::lock_guard lock(m_mutex);

  if (!m_mic) {
    const auto rate = params && params->rate > 0 ? params->rate : PREFERRED_RATE;
    m_mic = std::make_unique<retro_microphone>(rate);
  }

  return m_mic.get();
}

void QtMicrophone::closeMicrophone(retro_microphone_t *microphone) {
  std::lock_guard lock(m_mutex);

  if (!microphone || microphone != m_mic.get()) {
    return;
  }

  m_mic.reset();
  updateRecording();
}

bool QtMicrophone::getMicrophoneParameters(const retro_microphone_t *microphone, retro_microphone_params_t *params) {
  if (!microphone || !params) {
    return false;
  }

  params->rate = microphone->rate;
  return true;
}

bool QtMicrophone::setMicrophoneState(retro_microphone_t *microphone, const bool state) {
  std::lock_guard lock(m_mutex);

  if (!microphone) {
    return false;
  }

  microphone->active = state;
  updateRecording();
  return true;
}

bool QtMicrophone::getMicrophoneState(const retro_microphone_t *microphone) {
  std::lock_guard lock(m_mutex);
  return microphone && microphone->active;
}

int QtMicrophone::readMicrophone(retro_microphone_t *microphone, int16_t *samples, const size_t num_samples) {
  std::lock_guard lock(m_mutex);

  if (!microphone || !samples) {
    return 0;
  }

  std::fill_n(samples, num_samples, int16_t{0});

  if (microphone->active) {
    if (!m_heldSounds.empty()) {
      microphone->sounds.generate(*m_heldSounds.begin(), samples, num_samples);
    } else if (m_recording) {
      readRecording(samples, num_samples);
    }
  }

  return static_cast<int>(num_samples);
}

void QtMicrophone::readRecording(int16_t *samples, const size_t count) {
  // TODO
  // A full ring has been refusing new audio, so all of it is stale
  if (m_recording->getSize() == m_recording->getCapacity()) {
    m_recording->discardAll();
  }

  const auto keep = std::max(count, m_mic->rate * MAX_DELAY_MS / 1000);
  if (const auto waiting = m_recording->getSize(); waiting > keep) {
    m_recording->discardOldest(waiting - keep);
  }

  const auto heard = m_recording->pop(samples, count);
  std::transform(samples, samples + heard, samples, [gain = m_settings.gainPercent](const int sample) {
    return static_cast<int16_t>(
        std::clamp<int>(sample * gain / 100, std::numeric_limits<int16_t>::min(), std::numeric_limits<int16_t>::max()));
  });
}

void QtMicrophone::applySettings(const MicrophoneSettings &settings) {
  std::lock_guard lock(m_mutex);

  if (settings.buttonMode != m_settings.buttonMode) {
    m_toggledOn = false;
  }

  m_settings = settings;
  updateRecording();
}

void QtMicrophone::setPaused(const bool paused) {
  std::lock_guard lock(m_mutex);

  m_paused = paused;
  if (paused) {
    m_heldSounds.clear();
  }

  updateRecording();
}

std::optional<bool> QtMicrophone::setButtonHeld(const bool held) {
  std::lock_guard lock(m_mutex);

  const bool pressed = held && !m_buttonHeld;
  m_buttonHeld = held;

  const bool toggled = pressed && m_settings.enabled && m_settings.buttonMode == MicrophoneButtonMode::Toggle;
  if (toggled) {
    m_toggledOn = !m_toggledOn;
  }

  updateRecording();
  return toggled ? std::optional(m_toggledOn) : std::nullopt;
}

void QtMicrophone::setSoundHeld(const MicrophoneSound sound, const bool held) {
  std::lock_guard lock(m_mutex);

  if (held && !m_paused) {
    m_heldSounds.insert(sound);
  } else {
    m_heldSounds.erase(sound);
  }
}

void QtMicrophone::updateRecording() {
  const bool listening = m_settings.buttonMode == MicrophoneButtonMode::Always ||
                         (m_settings.buttonMode == MicrophoneButtonMode::Hold && m_buttonHeld) ||
                         (m_settings.buttonMode == MicrophoneButtonMode::Toggle && m_toggledOn);
  const bool record = listening && m_settings.enabled && !m_paused && m_mic && m_mic->active;

  if (record == (m_recording != nullptr)) {
    return;
  }

  if (record) {
    m_recording = std::make_shared<PcmRing>(m_mic->rate * RING_SECONDS);
    m_stream->start(m_mic->rate, m_recording);
  } else {
    m_recording.reset();
    m_stream->stop();
  }
}

} // namespace firelight::audio

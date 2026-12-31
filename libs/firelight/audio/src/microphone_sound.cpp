#include <firelight/audio/microphone_sound.hpp>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace firelight::audio {

namespace {
constexpr float BLOW_CUTOFF_HZ = 800.0f;
constexpr float BLOW_GAIN = 3.0f;
constexpr float FULL_SCALE = 32767.0f;
} // namespace

MicrophoneSoundGenerator::MicrophoneSoundGenerator(const unsigned sampleRate)
    : m_blowSmoothing(1.0f - std::exp(-2.0f * std::numbers::pi_v<float> * BLOW_CUTOFF_HZ /
                                      static_cast<float>(std::max(sampleRate, 1u)))) {}

void MicrophoneSoundGenerator::generate(const MicrophoneSound sound, int16_t *out, const size_t count) {
  std::uniform_real_distribution whiteNoise(-1.0f, 1.0f);

  for (size_t i = 0; i < count; ++i) {
    auto level = whiteNoise(m_random);
    if (sound == MicrophoneSound::Blow) {
      m_blowLevel += m_blowSmoothing * (level - m_blowLevel);
      level = std::clamp(m_blowLevel * BLOW_GAIN, -1.0f, 1.0f);
    }

    out[i] = static_cast<int16_t>(level * FULL_SCALE);
  }
}

} // namespace firelight::audio

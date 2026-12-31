#pragma once

#include <cstddef>
#include <cstdint>
#include <random>

namespace firelight::audio {

enum class MicrophoneSound { Blow, Noise };

class MicrophoneSoundGenerator {
public:
  explicit MicrophoneSoundGenerator(unsigned sampleRate);

  void generate(MicrophoneSound sound, int16_t *out, size_t count);

private:
  std::minstd_rand m_random;
  float m_blowSmoothing;
  float m_blowLevel = 0.0f;
};

} // namespace firelight::audio

#include <firelight/audio/microphone_sound.hpp>

#include <cmath>
#include <gtest/gtest.h>
#include <vector>

namespace firelight::audio {
namespace {

constexpr unsigned RATE = 44100;

std::vector<int16_t> generate(const MicrophoneSound sound) {
  MicrophoneSoundGenerator generator(RATE);
  std::vector<int16_t> samples(RATE);
  generator.generate(sound, samples.data(), samples.size());
  return samples;
}

double loudness(const std::vector<int16_t> &samples) {
  double sum = 0.0;
  for (const auto sample : samples) {
    sum += static_cast<double>(sample) * sample;
  }
  return std::sqrt(sum / static_cast<double>(samples.size()));
}

double averageStep(const std::vector<int16_t> &samples) {
  double sum = 0.0;
  for (size_t i = 1; i < samples.size(); ++i) {
    sum += std::abs(samples[i] - samples[i - 1]);
  }
  return sum / static_cast<double>(samples.size());
}

} // namespace

TEST(MicrophoneSoundTest, BothSoundsAreLoud) {
  EXPECT_GT(loudness(generate(MicrophoneSound::Blow)), 8000.0);
  EXPECT_GT(loudness(generate(MicrophoneSound::Noise)), 8000.0);
}

TEST(MicrophoneSoundTest, BlowingRumblesWhereNoiseHisses) {
  EXPECT_LT(averageStep(generate(MicrophoneSound::Blow)) * 3, averageStep(generate(MicrophoneSound::Noise)));
}

} // namespace firelight::audio

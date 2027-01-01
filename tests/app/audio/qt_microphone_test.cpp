#include "app/audio/qt_microphone.hpp"

#include <algorithm>
#include <gtest/gtest.h>
#include <vector>

namespace firelight::audio {
namespace {

constexpr unsigned RATE = 44100;
constexpr size_t FRAME = RATE / 60;

class FakeMicrophoneStream final : public IMicrophoneStream {
public:
  void start(const unsigned sampleRate, std::shared_ptr<PcmRing> ring) override {
    rate = sampleRate;
    recording = std::move(ring);
    ++starts;
  }

  void stop() override { recording.reset(); }

  void hear(const std::vector<int16_t> &samples) const {
    if (recording) {
      recording->push(samples.data(), samples.size());
    }
  }

  unsigned rate = 0;
  std::shared_ptr<PcmRing> recording;
  int starts = 0;
};

class QtMicrophoneTest : public testing::Test {
protected:
  void SetUp() override {
    m_microphone.applySettings({.buttonMode = MicrophoneButtonMode::Always});
    open(RATE);
  }

  void open(const unsigned rate) {
    const retro_microphone_params_t params{rate};
    m_handle = m_microphone.openMicrophone(&params);
    ASSERT_NE(m_handle, nullptr);
    ASSERT_TRUE(m_microphone.setMicrophoneState(m_handle, true));
  }

  std::vector<int16_t> read(const size_t count = FRAME) {
    std::vector<int16_t> samples(count, 99);
    EXPECT_EQ(m_microphone.readMicrophone(m_handle, samples.data(), count), static_cast<int>(count));
    return samples;
  }

  static bool isSilent(const std::vector<int16_t> &samples) {
    return std::ranges::all_of(samples, [](const int16_t sample) { return sample == 0; });
  }

  std::shared_ptr<FakeMicrophoneStream> m_stream = std::make_shared<FakeMicrophoneStream>();
  QtMicrophone m_microphone{m_stream};
  retro_microphone_t *m_handle = nullptr;
};

} // namespace

TEST_F(QtMicrophoneTest, TheCoreGetsTheRateItAskedFor) {
  m_microphone.closeMicrophone(m_handle);
  open(47605);

  retro_microphone_params_t params{};
  ASSERT_TRUE(m_microphone.getMicrophoneParameters(m_handle, &params));
  EXPECT_EQ(params.rate, 47605u);
  EXPECT_EQ(m_stream->rate, 47605u);
}

TEST_F(QtMicrophoneTest, ACoreWithNoPreferredRateGetsCdRate) {
  m_microphone.closeMicrophone(m_handle);
  m_handle = m_microphone.openMicrophone(nullptr);

  retro_microphone_params_t params{};
  ASSERT_TRUE(m_microphone.getMicrophoneParameters(m_handle, &params));
  EXPECT_EQ(params.rate, 44100u);
}

TEST_F(QtMicrophoneTest, HeardAudioReachesTheCore) {
  const std::vector<int16_t> heard(FRAME, 500);
  m_stream->hear(heard);

  EXPECT_EQ(read(), heard);
}

TEST_F(QtMicrophoneTest, AShortReadIsPaddedWithSilence) {
  m_stream->hear(std::vector<int16_t>(100, 500));

  const auto samples = read(300);

  EXPECT_EQ(std::ranges::count(samples, 500), 100);
  EXPECT_EQ(std::ranges::count(samples, 0), 200);
}

TEST_F(QtMicrophoneTest, OnlyTheNewestTenthOfASecondIsKept) {
  m_stream->hear(std::vector<int16_t>(RATE / 2, 1));
  m_stream->hear(std::vector<int16_t>(RATE / 10, 2));

  const auto samples = read(RATE / 10);

  EXPECT_EQ(std::ranges::count(samples, 2), RATE / 10);
}

TEST_F(QtMicrophoneTest, AFullRecordingIsStaleAndDropped) {
  m_stream->hear(std::vector<int16_t>(RATE * 2, 1));
  EXPECT_TRUE(isSilent(read()));

  m_stream->hear(std::vector<int16_t>(FRAME, 2));
  EXPECT_EQ(read(), std::vector<int16_t>(FRAME, 2));
}

TEST_F(QtMicrophoneTest, GainScalesAndClips) {
  m_microphone.applySettings({.gainPercent = 400, .buttonMode = MicrophoneButtonMode::Always});
  m_stream->hear({100, -100, 20000, -20000});

  EXPECT_EQ(read(4), (std::vector<int16_t>{400, -400, 32767, -32768}));
}

TEST_F(QtMicrophoneTest, HoldRecordsOnlyWhileTheButtonIsHeld) {
  m_microphone.applySettings({.buttonMode = MicrophoneButtonMode::Hold});
  EXPECT_FALSE(m_stream->recording);

  EXPECT_FALSE(m_microphone.setButtonHeld(true).has_value());
  EXPECT_TRUE(m_stream->recording);

  m_microphone.setButtonHeld(false);
  EXPECT_FALSE(m_stream->recording);
  EXPECT_TRUE(isSilent(read()));
}

TEST_F(QtMicrophoneTest, ToggleStartsOffAndFlipsOnEachPress) {
  m_microphone.applySettings({.buttonMode = MicrophoneButtonMode::Toggle});
  EXPECT_FALSE(m_stream->recording);

  EXPECT_EQ(m_microphone.setButtonHeld(true), true);
  EXPECT_FALSE(m_microphone.setButtonHeld(true).has_value());
  EXPECT_FALSE(m_microphone.setButtonHeld(false).has_value());
  EXPECT_TRUE(m_stream->recording);

  EXPECT_EQ(m_microphone.setButtonHeld(true), false);
  EXPECT_FALSE(m_stream->recording);
}

TEST_F(QtMicrophoneTest, AlwaysRecordsWithoutTheButton) { EXPECT_TRUE(m_stream->recording); }

TEST_F(QtMicrophoneTest, TurnedOffItOpensButIsSilentUntilTurnedOnMidGame) {
  m_microphone.applySettings({.enabled = false, .buttonMode = MicrophoneButtonMode::Always});
  EXPECT_FALSE(m_stream->recording);
  EXPECT_TRUE(isSilent(read()));

  m_microphone.applySettings({.buttonMode = MicrophoneButtonMode::Always});
  m_stream->hear(std::vector<int16_t>(FRAME, 7));
  EXPECT_EQ(read(), std::vector<int16_t>(FRAME, 7));
}

TEST_F(QtMicrophoneTest, PausingStopsRecordingUntilTheGameResumes) {
  m_microphone.setPaused(true);
  EXPECT_FALSE(m_stream->recording);

  m_microphone.setPaused(false);
  EXPECT_TRUE(m_stream->recording);
  EXPECT_EQ(m_stream->starts, 2);
}

TEST_F(QtMicrophoneTest, ClosingStopsRecording) {
  m_microphone.closeMicrophone(m_handle);
  EXPECT_FALSE(m_stream->recording);
}

TEST_F(QtMicrophoneTest, BlowAndNoiseAreHeardWithNoDeviceInEveryModeAndWhenTurnedOff) {
  for (const auto mode : {MicrophoneButtonMode::Hold, MicrophoneButtonMode::Toggle, MicrophoneButtonMode::Always}) {
    for (const bool enabled : {true, false}) {
      m_microphone.applySettings({.enabled = enabled, .buttonMode = mode});

      for (const auto sound : {MicrophoneSound::Blow, MicrophoneSound::Noise}) {
        m_microphone.setSoundHeld(sound, true);
        EXPECT_FALSE(isSilent(read()));

        m_microphone.setSoundHeld(sound, false);
        EXPECT_TRUE(isSilent(read()));
      }
    }
  }
}

TEST_F(QtMicrophoneTest, BlowingReplacesTheRealMicrophone) {
  m_stream->hear(std::vector<int16_t>(FRAME, 500));
  m_microphone.setSoundHeld(MicrophoneSound::Blow, true);

  EXPECT_NE(read(), std::vector<int16_t>(FRAME, 500));
}

TEST_F(QtMicrophoneTest, PausingEndsAHeldSound) {
  m_microphone.setSoundHeld(MicrophoneSound::Noise, true);
  m_microphone.setPaused(true);
  m_microphone.setPaused(false);

  EXPECT_TRUE(isSilent(read()));
}

} // namespace firelight::audio

#include "app/audio/audio_manager.hpp"
#include "app/audio/audio_output_stream.hpp"
#include "app/audio/audio_settings.hpp"

#include <firelight/settings/sqlite_settings_repository.hpp>

#include <algorithm>
#include <gtest/gtest.h>
#include <vector>

namespace firelight::audio {
namespace {

constexpr int CORE_RATE = 32000;
constexpr int DEVICE_RATE = 48000;
constexpr size_t CAPACITY = 8192;

class FakeOutputStream final : public AudioOutputStream {
public:
  explicit FakeOutputStream(settings::SettingsService &settings)
      : AudioOutputStream(settings, settings.forGame("hash", 3), std::make_shared<PlaybackBuffer>()) {
    getBuffer()->restart(CAPACITY, 1);
  }

  void open(const int coreSampleRate) override { openedFor = coreSampleRate; }
  [[nodiscard]] int getSampleRate() const override { return rate; }

  int openedFor = 0;
  int rate = DEVICE_RATE;
};

class AudioManagerTest : public testing::Test {
protected:
  void SetUp() override { m_audio.initialize(CORE_RATE); }

  void send(const size_t frames) {
    const std::vector<int16_t> sound(frames * PlaybackBuffer::CHANNELS, 1000);
    EXPECT_EQ(m_audio.receive(sound.data(), frames), frames);
  }

  std::vector<int16_t> play(const size_t frames) const {
    std::vector<int16_t> out(frames * PlaybackBuffer::CHANNELS, 99);
    m_stream->getBuffer()->render(out.data(), frames);
    return out;
  }

  [[nodiscard]] size_t held() const { return m_stream->getBuffer()->getSizeFrames(); }

  static bool isSilent(const std::vector<int16_t> &samples) {
    return std::ranges::all_of(samples, [](const int16_t sample) { return sample == 0; });
  }

  settings::SqliteSettingsRepository m_repository{":memory:"};
  settings::SettingsService m_settings{m_repository};
  FakeOutputStream *m_stream = new FakeOutputStream(m_settings);
  AudioManager m_audio{m_settings, m_stream};
};

TEST_F(AudioManagerTest, SoundIsResampledToTheDeviceRate) {
  EXPECT_EQ(m_stream->openedFor, CORE_RATE);

  send(3200);

  EXPECT_NEAR(static_cast<double>(held()), 4800.0, 64.0);
  EXPECT_FALSE(isSilent(play(1000)));
}

TEST_F(AudioManagerTest, VerySmallBatchesAreKept) {
  for (int i = 0; i < 320; ++i) {
    send(10);
  }

  EXPECT_NEAR(static_cast<double>(held()), 4800.0, 64.0);
}

TEST_F(AudioManagerTest, MutingPlaysSilenceWhileTheBufferKeepsFilling) {
  m_audio.setMuted(true);

  send(3200);

  EXPECT_TRUE(m_audio.isMuted());
  EXPECT_GT(held(), 4000U);
  EXPECT_TRUE(isSilent(play(4000)));
}

TEST_F(AudioManagerTest, SoundKeepsItsSpeedAfterTimeSpentFastForwarding) {
  const auto framesMadeFrom = [this](const size_t frames) {
    play(CAPACITY);
    send(frames);
    return held();
  };
  send(160);
  const auto before = framesMadeFrom(3200);

  m_audio.setMuted(true);
  for (int i = 0; i < 2000; ++i) {
    send(1600);
  }

  m_audio.setMuted(false);
  EXPECT_NEAR(static_cast<double>(framesMadeFrom(3200)), static_cast<double>(before), 30.0);
}

TEST_F(AudioManagerTest, TheMuteSettingSilencesGamesUntilItIsReset) {
  m_settings.setGlobalValue(MUTED_KEY, "true");
  send(1600);

  EXPECT_FALSE(m_audio.isMuted());
  EXPECT_TRUE(isSilent(play(held())));

  m_settings.resetGlobalValue(MUTED_KEY);
  send(1600);

  EXPECT_FALSE(isSilent(play(1000)));
}

TEST_F(AudioManagerTest, PausingHoldsWhatIsBuffered) {
  send(1600);
  const auto before = held();

  m_audio.setPaused(true);
  EXPECT_TRUE(isSilent(play(500)));
  EXPECT_EQ(held(), before);

  m_audio.setPaused(false);
  EXPECT_FALSE(isSilent(play(500)));
  EXPECT_EQ(held(), before - 500);
}

TEST_F(AudioManagerTest, TheBufferLevelIsNegativeUntilSomethingPlays) {
  EXPECT_LT(m_audio.getBufferLevel(), 0.0F);

  send(1600);
  play(1);

  EXPECT_GT(m_audio.getBufferLevel(), 0.0F);
}

TEST_F(AudioManagerTest, SoundIsDroppedWhileThereIsNoOutputAndReturnsWithIt) {
  send(160);
  const auto before = held();

  m_stream->rate = 0;
  send(1600);
  EXPECT_EQ(held(), before);

  m_stream->rate = 44100;
  send(3200);
  EXPECT_NEAR(static_cast<double>(held() - before), 4410.0, 64.0);
}

TEST_F(AudioManagerTest, ANewCoreRateIsResampledFromThatRate) {
  send(160);
  const auto before = held();

  m_audio.initialize(44100);
  send(4410);

  EXPECT_EQ(m_stream->openedFor, 44100);
  EXPECT_NEAR(static_cast<double>(held() - before), 4800.0, 64.0);
}

TEST_F(AudioManagerTest, LatencyComesFromTheGameThenThePlatformThenTheGlobalSetting) {
  EXPECT_EQ(m_stream->latencyMs(), DEFAULT_LATENCY_MS);

  m_settings.setGlobalValue(LATENCY_KEY, "100");
  EXPECT_EQ(m_stream->latencyMs(), 100);

  m_settings.setPlatformValue(3, LATENCY_KEY, "120");
  EXPECT_EQ(m_stream->latencyMs(), 120);

  m_settings.setGameValue("hash", LATENCY_KEY, "140");
  EXPECT_EQ(m_stream->latencyMs(), 140);
}

TEST_F(AudioManagerTest, LatencyStaysWithinItsLimits) {
  m_settings.setGlobalValue(LATENCY_KEY, "1");
  EXPECT_EQ(m_stream->latencyMs(), MIN_LATENCY_MS);

  m_settings.setGlobalValue(LATENCY_KEY, "9999");
  EXPECT_EQ(m_stream->latencyMs(), MAX_LATENCY_MS);

  m_settings.setGlobalValue(LATENCY_KEY, "nonsense");
  EXPECT_EQ(m_stream->latencyMs(), DEFAULT_LATENCY_MS);
}

} // namespace
} // namespace firelight::audio

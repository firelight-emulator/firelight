#pragma once

#include "firelight/libretro/audio_data_receiver.hpp"

#include <firelight/audio/audio_rate_controller.hpp>
#include <firelight/audio/audio_resampler.hpp>
#include <firelight/audio/playback_buffer.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/monitoring/monitor.hpp>
#include <firelight/settings/settings_service.hpp>

#include <atomic>
#include <memory>

namespace firelight::audio {
class AudioOutputStream;
}

class AudioManager final : public IAudioDataReceiver {
public:
  AudioManager(firelight::settings::SettingsService &settingsService, firelight::settings::GameSettings gameSettings);

  AudioManager(firelight::settings::SettingsService &settingsService, firelight::audio::AudioOutputStream *stream);

  ~AudioManager() override;

  size_t receive(const int16_t *data, size_t numFrames) override;

  void initialize(double newFreq) override;

  void setMuted(bool muted);

  [[nodiscard]] bool isMuted() const;

  void setPaused(bool paused);

  // -1 while nothing is playing
  [[nodiscard]] float getBufferLevel() const;

private:
  void refreshUserMuted();

  firelight::settings::SettingsService &m_settingsService;
  ScopedConnection m_settingChangedConnection;
  ScopedConnection m_settingResetConnection;

  firelight::audio::AudioOutputStream *m_stream = nullptr;
  std::shared_ptr<firelight::audio::PlaybackBuffer> m_buffer;

  firelight::audio::AudioResampler m_resampler;
  firelight::audio::AudioRateController m_rateController;

  std::atomic<bool> m_isMuted{false};
  std::atomic<bool> m_userMuted{false};

  int m_sampleRate = 0;
  int m_deviceSampleRate = 0;

  firelight::monitoring::Span m_audioBatchSpan = firelight::monitoring::Monitor::instance().span(
      "audio_batch", "Taking one batch of samples from the core through to the playback buffer");

  firelight::monitoring::Span m_resampleSpan =
      firelight::monitoring::Monitor::instance().span("resample", "Resampling one batch to the output's rate");

  firelight::monitoring::Series m_audioBufferSeries =
      firelight::monitoring::Monitor::instance().series("audio_buffer", "How full the playback buffer is, 0 to 1");

  firelight::monitoring::Series m_audioCorrectionSeries = firelight::monitoring::Monitor::instance().series(
      "audio_correction", "The rate correction applied to keep the playback buffer half full");

  firelight::monitoring::Series m_audioSamplesSeries = firelight::monitoring::Monitor::instance().series(
      "audio_samples", "How many sample frames one batch put into the playback buffer");
};

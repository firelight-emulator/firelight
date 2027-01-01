#pragma once

#include <firelight/audio/playback_buffer.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QAudioSink>
#include <QMediaDevices>
#include <QObject>
#include <QTimer>
#include <atomic>
#include <memory>

namespace firelight::audio {

class AudioOutputStream : public QObject {
  Q_OBJECT

public:
  AudioOutputStream(settings::SettingsService &settingsService, settings::GameSettings gameSettings,
                    std::shared_ptr<PlaybackBuffer> buffer);

  ~AudioOutputStream() override;

  virtual void open(int coreSampleRate);

  [[nodiscard]] virtual int getSampleRate() const;

  [[nodiscard]] std::shared_ptr<PlaybackBuffer> getBuffer() const;

  [[nodiscard]] int latencyMs() const;

private slots:
  void onAudioOutputsChanged();

  void onSinkStateChanged(QtAudio::State state);

private:
  void reopen();

  void scheduleReopen(int delayMs);

  void refreshVolume();

  settings::SettingsService &m_settingsService;
  settings::GameSettings m_gameSettings;
  std::shared_ptr<PlaybackBuffer> m_buffer;

  QMediaDevices *m_mediaDevices = nullptr;
  QTimer *m_reopenTimer = nullptr;

  int m_reopenBackoffMs = 0;

  ScopedConnection m_settingChangedConnection;
  ScopedConnection m_settingResetConnection;

  float m_volume = 1.0F;

  int m_coreSampleRate = 0;
  std::atomic<int> m_sampleRate{0};

  std::unique_ptr<QAudioSink> m_sink;
};

} // namespace firelight::audio

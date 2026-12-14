#pragma once

#include <firelight/audio/sfx_mixer.hpp>
#include <firelight/event_dispatcher.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSink>
#include <QByteArray>
#include <QHash>
#include <QMediaDevices>
#include <QObject>
#include <QSpan>
#include <QString>
#include <QTimer>
#include <QUrl>
#include <atomic>
#include <memory>
#include <vector>

namespace firelight::audio {

/// Muxes sound effects onto one audio stream, and keeps track of user inputs to know whether to play the sounds
class UiSoundPlayer : public QObject {
  Q_OBJECT

public:
  explicit UiSoundPlayer(settings::SettingsService &settingsService, QObject *parent = nullptr);

  ~UiSoundPlayer() override;

  void start();

  /// Reads, decodes and converts a qrc: or file: RIFF/WAVE file to the output's format, or returns the id it already
  /// has. Returns -1 if it can't be loaded
  Q_INVOKABLE int registerClip(const QUrl &source);

  Q_INVOKABLE void play(int clipId, qreal gain, int voices, qreal pitch = 1.0);

  class GuiInputScope {
  public:
    explicit GuiInputScope(UiSoundPlayer *player) : m_player(player), m_wasSpent(player->m_soundSpent) {
      m_player->m_soundSpent = false;
      ++m_player->m_inputDepth;
    }

    ~GuiInputScope() {
      --m_player->m_inputDepth;
      m_player->m_soundSpent = m_wasSpent;
    }

    GuiInputScope(const GuiInputScope &) = delete;

    GuiInputScope &operator=(const GuiInputScope &) = delete;

  private:
    UiSoundPlayer *m_player;
    bool m_wasSpent;
  };

  Q_INVOKABLE bool request(int clipId, qreal gain, int voices, qreal pitch = 1.0);

  Q_INVOKABLE void claim();

  /// Does a fade out
  Q_INVOKABLE void stop(int clipId);

  [[nodiscard]] Q_INVOKABLE bool isRunning() const;

private slots:
  void onAudioOutputsChanged();

  void onSinkStateChanged(QtAudio::State state);

private:
  // Picks a format the device actually supports, preferring its own preferred format
  [[nodiscard]] static QAudioFormat chooseFormat(const QAudioDevice &device);

  void reopen();

  void rebuildClips();

  void refreshVolume();

  int addClipFromBytes(const QByteArray &bytes);

  template <typename SampleType> void startSink(const QAudioDevice &device);

  template <typename SampleType> void renderInto(QSpan<SampleType> buffer);

  // Mixes in the noise floor that stops the output hardware powering down
  void addKeepAlive(float *samples, size_t frames, size_t channels);

  [[nodiscard]] static QString resolveResourcePath(const QUrl &source);

  // How many user inputs are being handled, nested ones included; zero means nothing a person did is in flight
  int m_inputDepth = 0;

  // Whether the input being handled has already sounded. Starts spent, so anything with no input behind it is silent
  bool m_soundSpent = true;

  settings::SettingsService &m_settingsService;
  SfxMixer m_mixer;

  bool m_started = false;

  std::vector<QByteArray> m_clipSources;
  QHash<QString, int> m_clipIdsByPath;

  QMediaDevices *m_mediaDevices = nullptr;
  QByteArray m_deviceId;
  QAudioFormat m_format;
  QTimer m_reopenTimer;

  // Grows each time a reopen fails so an output that is simply gone is not retried on a loop and resets as soon as
  // a stream starts
  int m_reopenBackoffMs = 0;

  ScopedConnection m_settingChangedConnection;
  ScopedConnection m_settingResetConnection;

  float m_volume = 1.0F;

  // Sized once per stream so the render callback never allocates
  std::vector<float> m_scratch;

  // Generator state for the keepalive noise. Touched only by the audio thread
  uint32_t m_keepAliveNoise = 22695477U;

  float m_keepAliveAmplitude = 0.0F;

  std::atomic_flag m_callbackSeen = ATOMIC_FLAG_INIT;

  std::unique_ptr<QAudioSink> m_sink;
};

} // namespace firelight::audio

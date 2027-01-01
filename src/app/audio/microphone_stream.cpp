#include "audio/microphone_stream.hpp"

#include "audio/audio_device_selection.hpp"
#include "audio/audio_settings.hpp"

#include <firelight/audio/audio_resampler.hpp>
#include <firelight/settings/setting_watcher.hpp>
#include <firelight/settings/settings_service.hpp>

#include <QAudioDevice>
#include <QAudioFormat>
#include <QAudioSource>
#include <QCoreApplication>
#include <QMediaDevices>
#include <QObject>
#include <QSpan>
#include <QThread>
#include <optional>
#include <spdlog/spdlog.h>

namespace firelight::audio {

class MicrophoneStream final : public QObject, public IMicrophoneStream {
public:
  ~MicrophoneStream() override { m_source.reset(); }

  void start(const unsigned sampleRate, std::shared_ptr<PcmRing> ring) override {
    QMetaObject::invokeMethod(
        this,
        [this, sampleRate, ring = std::move(ring)] {
          watchDevices();
          m_sampleRate = static_cast<int>(sampleRate);
          m_ring = ring;
          openSource();
        },
        Qt::QueuedConnection);
  }

  void stop() override {
    QMetaObject::invokeMethod(
        this,
        [this] {
          m_source.reset();
          m_ring.reset();
        },
        Qt::QueuedConnection);
  }

private:
  void watchDevices() {
    if (m_mediaDevices) {
      return;
    }

    m_mediaDevices = std::make_unique<QMediaDevices>();
    connect(m_mediaDevices.get(), &QMediaDevices::audioInputsChanged, this, &MicrophoneStream::followDevice);
    m_inputDeviceWatcher.emplace(*settings::SettingsService::instance(), INPUT_DEVICE_KEY, [this](const std::string &) {
      QMetaObject::invokeMethod(this, &MicrophoneStream::followDevice, Qt::QueuedConnection);
    });
  }

  void followDevice() {
    if (!m_ring) {
      return;
    }

    const bool working = m_source && m_source->error() == QtAudio::NoError;
    if (!working || selectInputDevice(*settings::SettingsService::instance()) != m_device) {
      openSource();
    }
  }

  void openSource() {
    m_source.reset();
    m_device = selectInputDevice(*settings::SettingsService::instance());

    if (m_device.isNull()) {
      spdlog::warn("[Microphone] No audio input device available");
      return;
    }

    QAudioFormat format;
    format.setSampleRate(m_sampleRate);
    format.setChannelCount(1);
    format.setSampleFormat(QAudioFormat::Int16);

    if (!m_device.isFormatSupported(format)) {
      format = m_device.preferredFormat();
      format.setChannelCount(1);
      format.setSampleFormat(QAudioFormat::Int16);
    }

    std::shared_ptr<AudioResampler> resampler;
    if (format.sampleRate() != m_sampleRate) {
      resampler = std::make_shared<AudioResampler>();
      resampler->initialize(format.sampleRate(), m_sampleRate, 1);
    }

    m_source = std::make_unique<QAudioSource>(m_device, format);
    m_source->start([ring = m_ring, resampler](const QSpan<const int16_t> heard) {
      if (!resampler) {
        ring->push(heard.data(), heard.size());
        return;
      }

      const auto converted = resampler->process(heard.data(), heard.size(), 0.0);
      ring->push(converted.data(), converted.size());
    });

    if (m_source->error() != QtAudio::NoError) {
      spdlog::warn("[Microphone] Capture failed to start (error {})", static_cast<int>(m_source->error()));
      m_source.reset();
    }
  }

  int m_sampleRate = 0;
  std::shared_ptr<PcmRing> m_ring;
  QAudioDevice m_device;
  std::unique_ptr<QAudioSource> m_source;
  std::unique_ptr<QMediaDevices> m_mediaDevices;
  std::optional<settings::SettingWatcher> m_inputDeviceWatcher;
};

std::shared_ptr<IMicrophoneStream> makeMicrophoneStream() {
  // Qt's audio objects belong to the GUI thread, so the stream is deleted there too
  std::shared_ptr<MicrophoneStream> stream(new MicrophoneStream(), [](MicrophoneStream *unused) {
    if (QThread::currentThread() == unused->thread()) {
      delete unused;
    } else {
      unused->deleteLater();
    }
  });

  if (const auto *app = QCoreApplication::instance(); app && app->thread() != QThread::currentThread()) {
    stream->moveToThread(app->thread());
  }

  return stream;
}

} // namespace firelight::audio

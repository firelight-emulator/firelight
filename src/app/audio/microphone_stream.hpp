#pragma once

#include <firelight/audio/pcm_ring.hpp>

#include <memory>

namespace firelight::audio {

class IMicrophoneStream {
public:
  virtual ~IMicrophoneStream() = default;

  virtual void start(unsigned sampleRate, std::shared_ptr<PcmRing> ring) = 0;
  virtual void stop() = 0;
};

[[nodiscard]] std::shared_ptr<IMicrophoneStream> makeMicrophoneStream();

} // namespace firelight::audio

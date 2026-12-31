#pragma once

#include <firelight/audio/microphone_sound.hpp>

namespace firelight::emulation {

class IEmulatorController {
public:
  virtual ~IEmulatorController() = default;

  [[nodiscard]] virtual float playbackMultiplier() const = 0;
  virtual void setPlaybackMultiplier(float multiplier) = 0;

  [[nodiscard]] virtual bool paused() const = 0;
  virtual void setPaused(bool paused) = 0;

  virtual void advanceOneFrame() = 0;

  /// Suspend points count from 1
  virtual void writeSuspendPoint(int index) = 0;
  virtual void loadSuspendPoint(int index) = 0;

  virtual void setMicrophoneSoundHeld(audio::MicrophoneSound sound, bool held) = 0;

  virtual void exitGame() = 0;
};

} // namespace firelight::emulation

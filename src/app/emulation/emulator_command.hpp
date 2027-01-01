#pragma once

#include <firelight/audio/microphone_sound.hpp>

namespace firelight::emulation {

enum class EmulatorCommandType {
  RunFrame,
  WriteRewindPoint,
  EmitRewindPoints,
  LoadRewindPoint,
  WriteSuspendPoint,
  LoadSuspendPoint,
  UndoLoadSuspendPoint,
  SetPlaybackMultiplier,
  ResetGame,
  SetMicrophoneSoundHeld
};

struct EmulatorCommand {
  EmulatorCommandType type = EmulatorCommandType::RunFrame;
  int suspendPointIndex = 0;
  int rewindPointIndex = 0;
  float playbackMultiplier = 1.0F;
  audio::MicrophoneSound microphoneSound = audio::MicrophoneSound::Blow;
  bool microphoneSoundHeld = false;
};

} // namespace firelight::emulation

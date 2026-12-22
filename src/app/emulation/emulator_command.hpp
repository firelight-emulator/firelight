#pragma once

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
  ResetGame
};

struct EmulatorCommand {
  EmulatorCommandType type = EmulatorCommandType::RunFrame;
  int suspendPointIndex = 0;
  int rewindPointIndex = 0;
  float playbackMultiplier = 1.0F;
};

} // namespace firelight::emulation

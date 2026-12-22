#pragma once

#include "service_accessor.hpp"

#include <QString>
#include <cstdint>
#include <string>
#include <vector>

namespace libretro {
class ICore;
}

namespace firelight::achievements {

// Only what the emulator still calls. Game sessions will replace it
class RAClient : ServiceAccessor {
public:
  void loadGame(int platformId, const QString &contentMd5);
  void unloadGame();
  void doFrame(::libretro::ICore *core);
  void reset();

  std::vector<uint8_t> serializeState();
  void deserializeState(const std::vector<uint8_t> &state);

  [[nodiscard]] bool loggedIn() const;
  [[nodiscard]] bool hardcoreModeActive() const;
};

} // namespace firelight::achievements

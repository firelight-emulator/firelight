#pragma once
#include "core_memory.hpp"
#include "types.hpp"

#include <cstdint>
#include <optional>
#include <span>
#include <vector>

namespace firelight::achievements {

enum class LoadResult { Loaded, NoAchievements, UnknownGame, NotSignedIn, NotAvailableOffline, Failed };

enum class HardcoreState {
  ON,
  OFF,
  OFF_WHILE_OFFLINE /// Indicates that the user requested hardcore but started the session offline
};

class IGameSession {
public:
  virtual ~IGameSession() = default;

  /// The first frame should wait for this, or achievements earned before the replies arrive are missed
  [[nodiscard]] virtual bool isWaitingForServer() const = 0;

  virtual void doFrame(ICoreMemory &memory) = 0;
  virtual void reset() = 0;

  [[nodiscard]] virtual std::vector<uint8_t> saveState() const = 0;
  virtual bool restoreState(std::span<const uint8_t> state) = 0;

  virtual bool setHardcore(bool enabled) = 0;
  [[nodiscard]] virtual HardcoreState getHardcoreState() const = 0;

  [[nodiscard]] virtual std::optional<LoadResult> getLoadResult() const = 0;
  [[nodiscard]] virtual std::optional<GameSummary> getLoadedGame() const = 0;

  /// TODO: Prob change this to return the actual unlocks
  /// Hardcore unlocks from this session the server hasn't confirmed. Unloading demotes them to casual
  [[nodiscard]] virtual unsigned unconfirmedHardcoreUnlocks() const = 0;
};

}
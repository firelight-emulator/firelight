#pragma once
#include "unlock_log.hpp"

#include <firelight/achievements/game_session.hpp>

#include <rcheevos_client.hpp>

namespace firelight::achievements {

class GameSession final : public IGameSession {
public:
  GameSession(RcheevosClient &client, IUnlockLog &log, std::string contentHash, bool hardcore);
  ~GameSession() override;

  [[nodiscard]] bool isWaitingForServer() const override;

  void doFrame(ICoreMemory &memory) override;
  void reset() override;

  [[nodiscard]] std::vector<uint8_t> saveState() const override;
  bool restoreState(std::span<const uint8_t> state) override;

  bool setHardcore(bool enabled) override;
  [[nodiscard]] HardcoreState getHardcoreState() const override;

  [[nodiscard]] std::optional<LoadResult> getLoadResult() const override;
  [[nodiscard]] std::optional<GameSummary> getLoadedGame() const override;

  [[nodiscard]] unsigned unconfirmedHardcoreUnlocks() const override;

private:
  RcheevosClient &m_client;
  IUnlockLog &m_log;
  std::string m_contentHash;
  std::optional<LoadResult> m_loadResult;

  uint64_t m_sessionId = 0;
};

} // namespace firelight::achievements
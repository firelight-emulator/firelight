#pragma once
#include <firelight/achievements/game_session.hpp>

#include <rcheevos_client.hpp>

namespace firelight::achievements {

class GameSession final : public IGameSession {
public:
  GameSession(RcheevosClient &client, std::string contentHash, bool hardcore);

  void doFrame(ICoreMemory &memory) override;
  void idle(ICoreMemory &memory) override;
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
  std::string m_contentHash;
  bool m_hardcore;
  std::optional<LoadResult> m_loadResult;
};

} // namespace firelight::achievements
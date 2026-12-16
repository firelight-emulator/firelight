#include "game_session.hpp"

#include <utility>

namespace firelight::achievements {

GameSession::GameSession(RcheevosClient &client, std::string contentHash, const bool hardcore)
    : m_client(client), m_contentHash(std::move(contentHash)), m_hardcore(hardcore) {}

void GameSession::doFrame(ICoreMemory &memory) {
  m_client.doFrame(memory);
}

void GameSession::idle(ICoreMemory &memory) {
  m_client.idle(memory);
}

void GameSession::reset() {
  m_client.reset();
}

std::vector<uint8_t> GameSession::saveState() const {
  return m_client.saveState();
}

bool GameSession::restoreState(const std::span<const uint8_t> state) {
  return m_client.restoreState(state);
}

bool GameSession::setHardcore(const bool enabled) {
  // TODO
  m_hardcore = enabled;
  return m_client.setHardcore(enabled);
}

HardcoreState GameSession::getHardcoreState() const {
  // TODO: here or in client?
  return m_client.getHardcoreState();
}

std::optional<LoadResult> GameSession::getLoadResult() const {
  return m_loadResult;
}

std::optional<GameSummary> GameSession::getLoadedGame() const {
  // TODO
  return std::nullopt;
}

unsigned GameSession::unconfirmedHardcoreUnlocks() const {
  // TODO
  return 0;
}
} // namespace firelight::achievements
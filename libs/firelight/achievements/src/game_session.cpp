#include "game_session.hpp"

#include <utility>

namespace firelight::achievements {

GameSession::GameSession(RcheevosClient &client, IUnlockLog &log, std::string contentHash, const bool hardcore)
    : m_client(client), m_log(log), m_contentHash(std::move(contentHash)),
      m_sessionId(m_client.loadGame(m_contentHash, hardcore, {})) {}

GameSession::~GameSession() {
  m_client.unloadGame(m_sessionId);
  m_log.demote(static_cast<int64_t>(m_sessionId));
}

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
  return m_client.setHardcore(enabled);
}

HardcoreState GameSession::getHardcoreState() const {
  return m_client.getHardcoreState();
}

std::optional<LoadResult> GameSession::getLoadResult() const {
  return m_client.getLoadResult();
}

std::optional<GameSummary> GameSession::getLoadedGame() const {
  return m_client.getLoadedGame();
}

unsigned GameSession::unconfirmedHardcoreUnlocks() const {
  return m_log.unconfirmedHardcoreIn(static_cast<int64_t>(m_sessionId));
}
} // namespace firelight::achievements
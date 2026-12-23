#pragma once

#include <firelight/achievements/achievement_service.hpp>
#include <firelight/achievements/events.hpp>
#include <firelight/event_dispatcher.hpp>

#include <libretro/libretro.h>
#include <memory>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace firelight::achievements {

class FakeAccount final : public IAccount {
public:
  void signIn(const std::string &username, const std::string &password,
              std::function<void(std::expected<UserProfile, SignInError>)>) override {
    signIns.emplace_back(username, password);
  }

  void signOut() override {
    current.reset();
    EventDispatcher::instance().publish(SignedOutEvent{});
  }

  [[nodiscard]] std::optional<UserProfile> user() const override { return current; }

  std::optional<UserProfile> current;
  std::vector<std::pair<std::string, std::string>> signIns;
};

struct FakeSessionState {
  std::string contentHash;
  bool startedInHardcore = false;
  bool running = false;

  std::optional<LoadResult> loadResult = LoadResult::Loaded;
  HardcoreState hardcore = HardcoreState::OFF;
  unsigned unconfirmedHardcoreUnlocks = 0;
  std::vector<uint8_t> progress;
  bool acceptsProgress = true;

  std::vector<uint8_t> ramSeenByFrames;
  int resets = 0;
};

class FakeGameSession final : public IGameSession {
public:
  explicit FakeGameSession(FakeSessionState &state) : m_state(state) { m_state.running = true; }

  ~FakeGameSession() override { m_state.running = false; }

  void doFrame(ICoreMemory &memory) override {
    m_state.ramSeenByFrames.push_back(*static_cast<uint8_t *>(memory.memoryData(RETRO_MEMORY_SYSTEM_RAM)));
  }

  void reset() override {
    ++m_state.resets;
    m_state.progress.clear();
  }

  [[nodiscard]] std::vector<uint8_t> saveState() const override { return m_state.progress; }

  bool restoreState(const std::span<const uint8_t> state) override {
    if (m_state.acceptsProgress) {
      m_state.progress.assign(state.begin(), state.end());
    }
    return m_state.acceptsProgress;
  }

  bool setHardcore(bool) override { return false; }

  [[nodiscard]] HardcoreState getHardcoreState() const override { return m_state.hardcore; }

  [[nodiscard]] std::optional<LoadResult> getLoadResult() const override { return m_state.loadResult; }

  [[nodiscard]] std::optional<GameSummary> getLoadedGame() const override { return std::nullopt; }

  [[nodiscard]] unsigned unconfirmedHardcoreUnlocks() const override { return m_state.unconfirmedHardcoreUnlocks; }

private:
  FakeSessionState &m_state;
};

class FakeAchievementService final : public IAchievementService {
public:
  IAccount &getAccount() override { return account; }

  [[nodiscard]] const IAchievementData &getData() const override { throw std::logic_error("Not used"); }

  [[nodiscard]] std::unique_ptr<IGameSession> startSession(const std::string &contentHash,
                                                           const bool hardcore) override {
    session.contentHash = contentHash;
    session.startedInHardcore = hardcore;
    return std::make_unique<FakeGameSession>(session);
  }

  void syncNow() override {}

  [[nodiscard]] unsigned unsentUnlocks() const override { return 0; }

  FakeAccount account;
  FakeSessionState session;
};

} // namespace firelight::achievements

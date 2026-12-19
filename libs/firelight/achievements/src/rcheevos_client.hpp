#pragma once
#include "conversions.hpp"
#include "firelight/achievements/account.hpp"
#include "firelight/achievements/game_session.hpp"
#include "rcheevos_gateway.hpp"
#include "reply_cache.hpp"

#include <firelight/achievements/credential_store.hpp>
#include <firelight/util/timer.hpp>

#include <mutex>
#include <rc_client.h>
#include <rc_libretro.h>
#include <spdlog/spdlog.h>
#include <unordered_map>

namespace firelight::achievements {

using SignInCallback = std::function<void(std::expected<UserProfile, SignInError>)>;
using LoadGameCallback = std::function<void(std::expected<GameSummary, LoadResult>)>;

class RcheevosClient final : public IAccount {
public:
  RcheevosClient(RcheevosGateway &gateway, ICredentialStore &credentialStore, const IReplyCache &replyCache);
  ~RcheevosClient() override;
  RcheevosClient(const RcheevosClient &) = delete;
  RcheevosClient &operator=(const RcheevosClient &) = delete;

  void signIn(const std::string &username, const std::string &password, SignInCallback callback) override;
  void signOut() override;
  [[nodiscard]] std::optional<UserProfile> user() const override;

  void unloadGame(uint64_t sessionId);
  uint64_t loadGame(const std::string &contentHash, bool hardcore, LoadGameCallback callback);
  [[nodiscard]] std::optional<LoadResult> getLoadResult() const;

  [[nodiscard]] std::optional<GameSummary> getLoadedGame() const;

  void doFrame(ICoreMemory &memory);
  void idle(ICoreMemory &memory);
  void reset();

  [[nodiscard]] std::vector<uint8_t> saveState() const;
  bool restoreState(std::span<const uint8_t> state);

  bool setHardcore(bool enabled);
  [[nodiscard]] HardcoreState getHardcoreState() const;
private:
  std::atomic<uint64_t> m_sessionId{0};

  rc_client_t *m_client;
  RcheevosGateway &m_gateway;
  ICredentialStore &m_credentialStore;
  const IReplyCache &m_replyCache;

  mutable std::mutex m_setsMutex;
  SetTypes m_setTypes;
  std::unordered_map<uint32_t, uint32_t> m_achievementSets;

  std::mutex m_frameMutex;

  std::atomic<std::optional<LoadResult>> m_loadResult{};

  ICoreMemory *m_memory = nullptr;
  rc_libretro_memory_regions_t m_memoryRegions{};
  bool m_memoryReady = false;

  util::Timer m_idleTimer;

  // Always unload regardless of session ID
  void unloadGame();

  void handleSignInResult(bool usingToken, int result, const char *errorMessage, const SignInCallback *callback);

  void readSets(const std::string &fileHash);
  [[nodiscard]] SetTypes setTypes() const;
  [[nodiscard]] AchievementInfo infoOf(const rc_client_achievement_t *achievement) const;

  /// ---- Static callbacks for rc_client_t ----

  static uint32_t readMemoryCallback(uint32_t address, uint8_t *buffer,
                                     uint32_t numBytes, rc_client_t *client);

  static void httpCallback(const rc_api_request_t *request,
                         rc_client_server_callback_t callback,
                         void *callbackData, rc_client_t *client);

  static void eventCallback(const rc_client_event_t *event, rc_client_t *client);

  static void logCallback(const char *message, const rc_client_t *client) {
    spdlog::info("[RetroAchievements] {}", message);
  }
};

} // namespace firelight::achievements
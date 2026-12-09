#pragma once
#include "SQLiteCpp/Database.h"
#include "achievement_repository.hpp"

namespace firelight::achievements {

class SqliteAchievementRepository final : public IAchievementRepository {
public:
  explicit SqliteAchievementRepository(std::string dbPath);

  virtual ~SqliteAchievementRepository() = default;

  std::optional<User> getUser(const std::string &username) const override;

  std::vector<User> listUsers() const override;

  bool createOrUpdateUser(const User &user) override;

  // Achievement Set Operations

  /**
   * @brief Creates or updates an achievement set in the database
   *
   * Stores achievement set metadata including name, icon URL, point totals,
   * and achievement counts. Uses upsert semantics.
   *
   * @param achievementSet The achievement set data to store
   * @return true if the operation succeeded, false on database error
   */
  bool create(AchievementSet achievementSet) override;

  /**
   * @brief Updates an existing achievement set's metadata
   *
   * Modifies the stored data for an achievement set that must already exist.
   * Does not affect associated achievements.
   *
   * @param achievementSet The achievement set with updated data
   * @return true if update succeeded, false if set doesn't exist or database
   * error
   */
  bool update(AchievementSet achievementSet) override;

  /**
   * @brief Retrieves a complete achievement set by ID
   *
   * Fetches the achievement set metadata and all associated achievements,
   * ordered by display order. Populates the achievements vector with
   * complete achievement data including all metadata fields.
   *
   * @param setId The unique identifier of the achievement set
   * @return The complete achievement set if found, std::nullopt otherwise
   */
  std::optional<AchievementSet>
  getAchievementSet(unsigned setId) const override;

  /**
   * @brief Retrieves achievement set by game content hash
   *
   * Looks up an achievement set using the game's content hash mapping.
   * Only includes achievements with active flags (flags == 3) and calculates
   * total points from included achievements. Used for automatic achievement
   * loading when games are launched.
   *
   * @param contentHash The game's content fingerprint hash
   * @return The achievement set if mapping exists, std::nullopt otherwise
   */
  [[nodiscard]] std::optional<AchievementSet>
  getAchievementSetByContentHash(const std::string &contentHash) const override;

  std::optional<int> getGameId(const std::string &contentHash) const override;

  std::optional<std::string> getGameHash(unsigned setId) const override;

  // Individual Achievement Operations

  /**
   * @brief Creates or updates an individual achievement
   *
   * Stores complete achievement data including name, description, points,
   * icon URL, type, display order, flags, and set association. Uses upsert
   * semantics for both creation and updates.
   *
   * @param achievement The achievement data to store
   * @return true if the operation succeeded, false on database error
   */
  bool create(Achievement achievement) override;

  std::optional<Achievement>
  getAchievement(unsigned achievementId) const override;

  // Achievement Progress Operations

  /**
   * @brief Creates or updates user progress for an achievement
   *
   * Tracks incremental progress (numerator/denominator) for achievements
   * that require multiple steps or accumulated actions. Uses composite
   * primary key of username and achievement ID for upsert behavior.
   *
   * @param progress The progress data to store or update
   * @return true if the operation succeeded, false on database error
   */
  bool create(AchievementProgress progress) override;

  // Content Hash Mapping Operations

  /**
   * @brief Associates a content hash with an achievement set
   *
   * Creates or updates a mapping between a game's content hash and its
   * achievement set. This enables automatic achievement loading based on
   * game content fingerprinting. Uses upsert semantics to allow remapping.
   *
   * @param contentHash The game's content hash
   * @param setId The achievement set ID to associate
   * @return true if the mapping was stored successfully, false on database
   * error
   */
  bool setGameId(const std::string &contentHash, int setId) override;

  // User Unlock Operations

  [[nodiscard]] std::optional<UserUnlock>
  getUserUnlock(const std::string &username,
                unsigned achievementId) const override;

  /**
   * @brief Creates or updates user unlock status for an achievement
   *
   * Records achievement completion status for both normal and hardcore modes,
   * including unlock timestamps and sync status with remote services. Uses
   * upsert semantics based on the combination of username and achievement ID.
   *
   * @param unlock The unlock data to store or update
   * @return true if the operation succeeded, false on database error
   */
  bool createOrUpdate(UserUnlock unlock) override;

  /**
   * @brief Retrieves all user unlocks for a specific achievement set
   *
   * Fetches all achievement unlock records for a given user within a specific
   * achievement set, ordered by the achievement's display order. This is useful
   * for displaying a user's progress through all achievements in a game.
   *
   * @param username The username to query unlock records for
   * @param setId The achievement set ID to filter unlocks by
   * @return Vector of UserUnlock records, empty if none found or on error
   */
  std::vector<UserUnlock> getAllUserUnlocks(const std::string &username,
                                            unsigned setId) const override;

  /**
   * @brief Retrieves all unsynced user unlock records for a specific user
   *
   * Fetches all achievement unlock records for a given user that have not yet
   * been synchronized with remote services (synced = false). This is essential
   * for offline achievement tracking, allowing the system to identify which
   * unlocks need to be uploaded when connectivity is restored.
   *
   * The method returns unlocks across all achievement sets for the specified
   * user, regardless of the achievement set they belong to. This provides a
   * comprehensive view of all pending synchronization work for a user.
   *
   * Use cases:
   * - Offline achievement synchronization when connectivity is restored
   * - Identifying achievements earned while offline
   * - Progress backup and recovery operations
   * - Debugging synchronization issues
   *
   * @param username The username to query unsynced unlock records for
   * @return Vector of UserUnlock records with synced=false, empty if none found
   *         or on database error
   *
   * @note This method does not filter by achievement set - it returns all
   *       unsynced unlocks for the user across all games/sets
   * @note The returned unlocks include both normal and hardcore mode completion
   *       data with their respective timestamps
   * @note Database errors are logged but do not throw exceptions - an empty
   *       vector is returned instead
   *
   * @see createOrUpdate(UserUnlock) to mark unlocks as synced after successful
   *      upload
   * @see getAllUserUnlocks() to get all unlocks for a specific achievement set
   */
  std::vector<UserUnlock>
  getAllUnsyncedUserUnlocks(const std::string &username) const override;

  // Patch Response Caching Operations

  std::optional<PatchResponse> getPatchResponse(int gameId) const override;

  /**
   * @brief Caches RetroAchievements patch response data
   *
   * Stores complete patch response JSON data in binary format for later
   * offline retrieval. Enables achievement functionality without requiring
   * constant network connectivity.
   *
   * @param patchResponse The patch response data to cache
   * @return true if caching succeeded, false on database error
   */
  bool create(PatchResponse patchResponse) override;

private:
  std::string m_databaseFile;

  std::unique_ptr<SQLite::Database> m_database;
};

} // namespace firelight::achievements
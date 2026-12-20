#include <chrono>
#include <conversions.hpp>
#include <cstdio>
#include <gtest/gtest.h>

namespace firelight::achievements {

namespace {
constexpr time_t UNLOCKED_AT = 1700000000;

rc_client_achievement_t achievement(const char *measuredProgress = "") {
  rc_client_achievement_t achievement{};
  achievement.title = "Title";
  achievement.description = "Description";
  achievement.badge_url = "https://media.retroachievements.org/Badge/00042.png";
  achievement.badge_locked_url = "https://media.retroachievements.org/Badge/00042_lock.png";
  achievement.id = 42;
  achievement.points = 10;
  achievement.rarity = 12.5f;
  achievement.rarity_hardcore = 3.5f;
  achievement.type = RC_CLIENT_ACHIEVEMENT_TYPE_STANDARD;
  std::snprintf(achievement.measured_progress, sizeof(achievement.measured_progress), "%s", measuredProgress);
  return achievement;
}

rc_client_achievement_t unlockedAchievement(const uint8_t unlocked) {
  auto unlockedAchievement = achievement();
  unlockedAchievement.unlocked = unlocked;
  unlockedAchievement.unlock_time = UNLOCKED_AT;
  return unlockedAchievement;
}
} // namespace

TEST(ConversionsTest, AchievementInfoCopiesTheAchievement) {
  const auto source = achievement();

  const auto info = toAchievementInfo(&source);

  EXPECT_EQ(info.id, 42u);
  EXPECT_EQ(info.title, "Title");
  EXPECT_EQ(info.description, "Description");
  EXPECT_EQ(info.badgeUrl, source.badge_url);
  EXPECT_EQ(info.badgeLockedUrl, source.badge_locked_url);
  EXPECT_EQ(info.points, 10u);
  EXPECT_FLOAT_EQ(info.rarity, 12.5f);
  EXPECT_FLOAT_EQ(info.rarityHardcore, 3.5f);
  EXPECT_EQ(info.type, "standard");
}

TEST(ConversionsTest, AchievementTypesHaveNames) {
  auto source = achievement();

  source.type = RC_CLIENT_ACHIEVEMENT_TYPE_PROGRESSION;
  EXPECT_EQ(toAchievementInfo(&source).type, "progression");
  source.type = RC_CLIENT_ACHIEVEMENT_TYPE_WIN;
  EXPECT_EQ(toAchievementInfo(&source).type, "win");
  source.type = RC_CLIENT_ACHIEVEMENT_TYPE_MISSABLE;
  EXPECT_EQ(toAchievementInfo(&source).type, "missable");
}

TEST(ConversionsTest, LockedAchievementHasNoUnlockTimes) {
  const auto source = achievement();

  const auto info = toAchievementInfo(&source);

  EXPECT_FALSE(info.earnedAt.has_value());
  EXPECT_FALSE(info.earnedHardcoreAt.has_value());
}

TEST(ConversionsTest, CasualUnlockHasACasualUnlockTime) {
  const auto source = unlockedAchievement(RC_CLIENT_ACHIEVEMENT_UNLOCKED_CASUAL);

  const auto info = toAchievementInfo(&source);

  EXPECT_EQ(info.earnedAt, std::chrono::system_clock::from_time_t(UNLOCKED_AT));
  EXPECT_FALSE(info.earnedHardcoreAt.has_value());
}

TEST(ConversionsTest, HardcoreUnlockHasBothUnlockTimes) {
  const auto source = unlockedAchievement(RC_CLIENT_ACHIEVEMENT_UNLOCKED_BOTH);

  const auto info = toAchievementInfo(&source);

  EXPECT_EQ(info.earnedAt, std::chrono::system_clock::from_time_t(UNLOCKED_AT));
  EXPECT_EQ(info.earnedHardcoreAt, std::chrono::system_clock::from_time_t(UNLOCKED_AT));
}

TEST(ConversionsTest, ProgressReadsValueAndTarget) {
  const auto source = achievement("12/50");

  const auto progress = toProgress(&source);

  EXPECT_EQ(progress.value, 12u);
  EXPECT_EQ(progress.target, 50u);
}

TEST(ConversionsTest, ProgressIgnoresThousandsSeparators) {
  const auto source = achievement("1,234/5,000");

  const auto progress = toProgress(&source);

  EXPECT_EQ(progress.value, 1234u);
  EXPECT_EQ(progress.target, 5000u);
}

TEST(ConversionsTest, PercentProgressIsOutOfOneHundred) {
  const auto source = achievement("75%");

  const auto progress = toProgress(&source);

  EXPECT_EQ(progress.value, 75u);
  EXPECT_EQ(progress.target, 100u);
}

TEST(ConversionsTest, ProgressKeepsTheTextAsShown) {
  const auto source = achievement("1,234/5,000");

  EXPECT_EQ(toProgress(&source).text, "1,234/5,000");
}

} // namespace firelight::achievements

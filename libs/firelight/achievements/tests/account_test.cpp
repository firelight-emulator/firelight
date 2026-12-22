#include "achievements_test.hpp"
#include "log_hook.hpp"

namespace firelight::achievements {

class AccountTest : public AchievementsTest {};

TEST_F(AccountTest, NobodyIsSignedInAtFirst) { EXPECT_FALSE(account().user().has_value()); }

TEST_F(AccountTest, PasswordSignInReturnsTheProfile) {
  const auto result = signIn();

  ASSERT_TRUE(result.has_value());
  EXPECT_EQ(result->username, USERNAME);
  EXPECT_EQ(result->score, SCORE);
  EXPECT_EQ(result->casualScore, SOFTCORE_SCORE);
  EXPECT_FALSE(result->avatarUrl.empty());
}

TEST_F(AccountTest, SignedInUserMatchesTheProfile) {
  ASSERT_TRUE(signIn().has_value());

  const auto user = account().user();
  ASSERT_TRUE(user.has_value());
  EXPECT_EQ(user->username, USERNAME);
  EXPECT_EQ(user->score, SCORE);
  EXPECT_EQ(user->casualScore, SOFTCORE_SCORE);
}

TEST_F(AccountTest, PasswordSignInSavesTheToken) {
  ASSERT_TRUE(signIn().has_value());

  const auto saved = credentials.loadCredentials();
  ASSERT_TRUE(saved.has_value());
  EXPECT_EQ(saved->username, USERNAME);
  EXPECT_EQ(saved->token, server.tokenOf(USERNAME));
}

TEST_F(AccountTest, PasswordSignInPublishesSignedIn) {
  ASSERT_TRUE(signIn().has_value());

  ASSERT_TRUE(events.waitFor<SignedInEvent>());
  EXPECT_EQ(events.last<SignedInEvent>()->user.username, USERNAME);
}

TEST_F(AccountTest, PasswordSignInPublishesNoScoresChange) {
  ASSERT_TRUE(signIn().has_value());

  EXPECT_FALSE(events.waitFor<ScoresChangedEvent>(1, std::chrono::milliseconds(200)));
}

TEST_F(AccountTest, WrongPasswordFailsAsWrongPassword) {
  const auto result = signIn(USERNAME, "not-the-password");

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error(), SignInError::WrongPassword);
  EXPECT_FALSE(account().user().has_value());
}

TEST_F(AccountTest, UnknownUserFailsAsWrongPassword) {
  const auto result = signIn("Nobody", PASSWORD);

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error(), SignInError::WrongPassword);
}

TEST_F(AccountTest, FailedSignInPublishesTheReason) {
  ASSERT_FALSE(signIn(USERNAME, "not-the-password").has_value());

  ASSERT_TRUE(events.waitFor<SignInFailedEvent>());
  const auto failed = events.last<SignInFailedEvent>();
  EXPECT_EQ(failed->reason, SignInError::WrongPassword);
  EXPECT_FALSE(failed->message.empty());
}

TEST_F(AccountTest, FailedSignInSavesNothing) {
  ASSERT_FALSE(signIn(USERNAME, "not-the-password").has_value());

  EXPECT_FALSE(credentials.loadCredentials().has_value());
}

TEST_F(AccountTest, BannedUserFailsAsAccessDenied) {
  server.ban(USERNAME);

  const auto result = signIn();

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error(), SignInError::AccessDenied);
}

TEST_F(AccountTest, PasswordSignInWhileOfflineFailsAsOffline) {
  server.disconnect();

  const auto result = signIn();

  ASSERT_FALSE(result.has_value());
  EXPECT_EQ(result.error(), SignInError::Offline);
}

TEST_F(AccountTest, SavedTokenSignsInAtStartup) {
  ASSERT_TRUE(signInWithSavedToken());

  EXPECT_EQ(account().user()->username, USERNAME);
  EXPECT_EQ(account().user()->score, SCORE);
  EXPECT_TRUE(events.waitFor<SignedInEvent>());
}

TEST_F(AccountTest, ExpiredSavedTokenFailsAsExpiredToken) {
  server.expireToken(USERNAME);
  credentials.saveCredentials({.username = USERNAME, .token = server.tokenOf(USERNAME)});

  service();

  ASSERT_TRUE(events.waitFor<SignInFailedEvent>());
  EXPECT_EQ(events.last<SignInFailedEvent>()->reason, SignInError::ExpiredToken);
  EXPECT_FALSE(account().user().has_value());
}

TEST_F(AccountTest, ExpiredSavedTokenPublishesNoScoresChange) {
  ASSERT_TRUE(signIn().has_value());
  server.expireToken(USERNAME);
  events.clear();

  restartService();

  ASSERT_TRUE(events.waitFor<SignInFailedEvent>());
  EXPECT_FALSE(events.waitFor<ScoresChangedEvent>(1, std::chrono::milliseconds(200)));
}

TEST_F(AccountTest, PasswordSignInAfterTheTokenExpiredSavesTheNewToken) {
  server.expireToken(USERNAME);

  ASSERT_TRUE(signIn().has_value());

  EXPECT_EQ(credentials.loadCredentials()->token, server.tokenOf(USERNAME));
}

TEST_F(AccountTest, SignOutForgetsTheUser) {
  ASSERT_TRUE(signIn().has_value());

  account().signOut();

  EXPECT_FALSE(account().user().has_value());
}

TEST_F(AccountTest, SignOutClearsTheSavedToken) {
  ASSERT_TRUE(signIn().has_value());

  account().signOut();

  EXPECT_FALSE(credentials.loadCredentials().has_value());
}

TEST_F(AccountTest, SignOutPublishesSignedOut) {
  ASSERT_TRUE(signIn().has_value());

  account().signOut();

  EXPECT_TRUE(events.has<SignedOutEvent>());
}

TEST_F(AccountTest, SignOutEndsTheRunningGame) {
  ASSERT_TRUE(signIn().has_value());
  startGame();

  account().signOut();

  EXPECT_TRUE(events.has<GameUnloadedEvent>());
  EXPECT_EQ(session().getLoadResult(), LoadResult::NotSignedIn);
  EXPECT_FALSE(session().getLoadedGame().has_value());
}

TEST_F(AccountTest, SignedOutUserCanSignInAgain) {
  ASSERT_TRUE(signIn().has_value());
  account().signOut();

  ASSERT_TRUE(signIn().has_value());

  EXPECT_EQ(account().user()->username, USERNAME);
}

TEST_F(AccountTest, SigningOutJustAsSignInFinishesLeavesNobodySignedIn) {
  const LogHook signOutThere("logged in successfully", [this] { account().signOut(); });

  const auto result = signIn();

  EXPECT_FALSE(result.has_value());
  EXPECT_FALSE(account().user().has_value());
  EXPECT_FALSE(credentials.loadCredentials().has_value());
  EXPECT_FALSE(events.has<SignedInEvent>());
}

TEST_F(AccountTest, SavedTokenSignsInOfflineFromTheLastAnswer) {
  ASSERT_TRUE(signIn().has_value());
  server.disconnect();

  restartService();

  ASSERT_TRUE(waitUntil([this] { return account().user().has_value(); }));
  EXPECT_EQ(account().user()->username, USERNAME);
  EXPECT_EQ(account().user()->score, SCORE);
  EXPECT_EQ(account().user()->casualScore, SOFTCORE_SCORE);
}

TEST_F(AccountTest, OfflineSignInKeepsTheSavedToken) {
  ASSERT_TRUE(signIn().has_value());
  const auto token = credentials.loadCredentials()->token;
  server.disconnect();

  restartService();
  ASSERT_TRUE(waitUntil([this] { return account().user().has_value(); }));

  ASSERT_TRUE(credentials.loadCredentials().has_value());
  EXPECT_EQ(credentials.loadCredentials()->token, token);
}

} // namespace firelight::achievements

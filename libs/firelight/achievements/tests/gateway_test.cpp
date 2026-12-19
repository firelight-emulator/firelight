#include "achievements_test.hpp"
#include "fake_reply_cache.hpp"
#include "fake_unlock_log.hpp"

#include <future>
#include <map>
#include <nlohmann/json.hpp>
#include <rc_api_request.h>
#include <rcheevos_gateway.hpp>

namespace firelight::achievements {

namespace {
const std::string URL = "https://retroachievements.org/dorequest.php";
const std::string CONTENT_TYPE = "application/x-www-form-urlencoded";
constexpr int64_t SESSION_ID = 1;

nlohmann::json parse(const HttpResponse &response) { return nlohmann::json::parse(response.body, nullptr, false); }
} // namespace

class GatewayTest : public testing::Test {
protected:
  GatewayTest() {
    addTestContent(server);
    credentials.save({.username = USERNAME, .token = server.tokenOf(USERNAME)});
  }

  ~GatewayTest() override { server.releaseRequests(); }

  std::string body(const std::string &call, std::map<std::string, std::string> params) const {
    if (!params.contains("p")) {
      params.try_emplace("u", USERNAME);
      params.try_emplace("t", server.tokenOf(USERNAME));
    }

    std::string body = "r=" + call;
    for (const auto &[key, value] : params) {
      body += "&" + key + "=" + value;
    }
    return body;
  }

  void post(const std::string &call, std::map<std::string, std::string> params = {}) {
    gateway.post(URL, body(call, std::move(params)), CONTENT_TYPE, SESSION_ID, [](const HttpResponse &) {});
  }

  HttpResponse send(const std::string &call, std::map<std::string, std::string> params = {}) {
    const auto done = std::make_shared<std::promise<HttpResponse>>();
    auto reply = done->get_future();
    gateway.post(URL, body(call, std::move(params)), CONTENT_TYPE, SESSION_ID,
                 [done](const HttpResponse &response) { done->set_value(response); });

    if (reply.wait_for(FakeRaServer::WAIT) != std::future_status::ready) {
      ADD_FAILURE() << "No reply to " << call;
      return {};
    }
    return reply.get();
  }

  void goOffline() {
    server.disconnect();
    send("ping");
  }

  FakeRaServer server;
  FakeCredentialStore credentials;
  FakeReplyCache cache;
  FakeUnlockLog log;
  RcheevosGateway gateway{server, credentials, cache, log};
};

TEST_F(GatewayTest, StartsOnline) {
  EXPECT_TRUE(gateway.isOnline());
  EXPECT_FALSE(gateway.startedOffline());
}

TEST_F(GatewayTest, PassesRequestsToTheServerWhileOnline) {
  const auto reply = send("login2");

  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(parse(reply)["User"], USERNAME);
  EXPECT_EQ(server.requests(ServerCall::Login).size(), 1u);
}

TEST_F(GatewayTest, PassesTheServersRefusalBackAndStaysOnline) {
  const auto reply = send("login2", {{"u", USERNAME}, {"p", "not-the-password"}});

  EXPECT_EQ(reply.status, 401);
  EXPECT_EQ(parse(reply)["Code"], "invalid_credentials");
  EXPECT_TRUE(gateway.isOnline());
}

TEST_F(GatewayTest, SavesEachAnsweredReply) {
  send("achievementsets", {{"m", GAME_HASH}});

  EXPECT_EQ(cache.savedTypes(), std::vector{RequestType::AchievementSets});
}

TEST_F(GatewayTest, GoesOfflineWhenTheServerDoesNotAnswer) {
  server.disconnect();

  send("ping");

  EXPECT_FALSE(gateway.isOnline());
}

TEST_F(GatewayTest, GoesOfflineOnAServerError) {
  server.respondTo(ServerCall::Ping, {503, "Service Unavailable"});

  send("ping");

  EXPECT_FALSE(gateway.isOnline());
}

TEST_F(GatewayTest, AnswersTheRequestThatFoundTheServerGone) {
  server.disconnect();

  const auto reply = send("ping");

  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(parse(reply)["Success"], true);
}

TEST_F(GatewayTest, SendsNothingWhileOffline) {
  goOffline();
  server.reconnect();
  const auto sent = server.requests().size();

  send("ping");
  send("achievementsets", {{"m", GAME_HASH}});

  EXPECT_EQ(server.requests().size(), sent);
}

TEST_F(GatewayTest, OfflinePasswordSignInFails) {
  goOffline();

  const auto reply = send("login2", {{"u", USERNAME}, {"p", PASSWORD}});

  EXPECT_EQ(reply.status, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
  EXPECT_FALSE(reply.body.empty());
}

TEST_F(GatewayTest, OfflineTokenSignInIsReplayedFromTheCache) {
  send("login2", {{"u", USERNAME}, {"p", PASSWORD}});
  goOffline();

  const auto reply = send("login2");

  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(parse(reply)["User"], USERNAME);
  const auto replays = cache.loginReplays();
  ASSERT_EQ(replays.size(), 1u);
  EXPECT_EQ(replays[0].first, USERNAME);
  EXPECT_EQ(replays[0].second, server.tokenOf(USERNAME));
}

TEST_F(GatewayTest, OfflineGameDataIsReplayedFromTheCache) {
  const auto online = send("achievementsets", {{"m", GAME_HASH}});
  goOffline();

  const auto offline = send("achievementsets", {{"m", GAME_HASH}});

  EXPECT_EQ(offline.status, online.status);
  EXPECT_EQ(offline.body, online.body);
}

TEST_F(GatewayTest, OfflineGameDataThatWasNeverSavedIsNotAvailable) {
  goOffline();

  const auto reply = send("achievementsets", {{"m", GAME_HASH}});

  EXPECT_EQ(reply.status, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
  EXPECT_FALSE(reply.body.empty());
}

TEST_F(GatewayTest, OnlineSessionIsNotStartedOffline) {
  send("startsession", {{"g", std::to_string(GAME_ID)}, {"m", GAME_HASH}});

  EXPECT_FALSE(gateway.startedOffline());
}

TEST_F(GatewayTest, OfflineSessionIsStartedOffline) {
  goOffline();

  const auto reply = send("startsession", {{"g", std::to_string(GAME_ID)}, {"m", GAME_HASH}});

  EXPECT_EQ(reply.status, 200);
  EXPECT_TRUE(gateway.startedOffline());
}

TEST_F(GatewayTest, SyncThatReachesTheServerBringsItBackOnline) {
  goOffline();
  send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "0"}, {"m", GAME_HASH}});
  server.reconnect();

  gateway.sync();
  ASSERT_TRUE(server.waitForAwards(1));
  send("ping");

  EXPECT_TRUE(gateway.isOnline());
  EXPECT_EQ(server.requests(ServerCall::Ping).size(), 1u);
}

TEST_F(GatewayTest, OfflinePingSucceeds) {
  goOffline();

  EXPECT_EQ(parse(send("ping"))["Success"], true);
}

TEST_F(GatewayTest, OfflineLeaderboardEntrySucceeds) {
  goOffline();

  EXPECT_EQ(parse(send("submitlbentry", {{"i", "1"}, {"s", "100"}}))["Success"], true);
}

TEST_F(GatewayTest, OfflineRequestItCannotBuildFails) {
  goOffline();

  const auto reply = send("gameinfolist", {{"g", std::to_string(GAME_ID)}});

  EXPECT_EQ(reply.status, RC_API_SERVER_RESPONSE_CLIENT_ERROR);
}

TEST_F(GatewayTest, OnlineUnlockIsWrittenToTheLog) {
  send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  EXPECT_EQ(log.recorded().size(), 1u);
}

TEST_F(GatewayTest, UnlockIsWrittenToTheLogBeforeItIsSent) {
  server.holdRequests();
  post("ping", {{"g", std::to_string(GAME_ID)}});
  ASSERT_TRUE(server.waitForHeldRequest(ServerCall::Ping));

  post("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  // The gateway's thread is stuck sending the ping, so only post() itself can have written the entry
  EXPECT_EQ(log.recorded().size(), 1u);
}

TEST_F(GatewayTest, OnlineUnlockRecordsTheServersAnswer) {
  send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  const auto results = log.results();
  ASSERT_EQ(results.size(), 1u);
  EXPECT_EQ(results[0].second.status, 200);
}

TEST_F(GatewayTest, OfflineUnlockIsWrittenToTheLog) {
  goOffline();

  send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  EXPECT_EQ(log.recorded().size(), 1u);
}

TEST_F(GatewayTest, OfflineUnlockIsAnsweredWithSuccess) {
  goOffline();

  const auto reply = send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  EXPECT_EQ(reply.status, 200);
  EXPECT_EQ(parse(reply)["Success"], true);
}

TEST_F(GatewayTest, OfflineUnlockReplyNamesTheAchievement) {
  goOffline();

  const auto reply = send("awardachievement", {{"a", std::to_string(FIRST_CORE)}, {"h", "1"}, {"m", GAME_HASH}});

  EXPECT_EQ(parse(reply)["AchievementID"], FIRST_CORE);
}

} // namespace firelight::achievements

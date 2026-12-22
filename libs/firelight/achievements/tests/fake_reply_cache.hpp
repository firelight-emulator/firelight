#pragma once

#include "fake_ra_server.hpp"
#include "write_order.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <map>
#include <mutex>
#include <nlohmann/json.hpp>
#include <optional>
#include <rc_api_request.h>
#include <reply_cache.hpp>
#include <request.hpp>
#include <string>
#include <tuple>
#include <utility>
#include <vector>

namespace firelight::achievements {

class FakeReplyCache final : public IReplyCache {
public:
  void saveResponse(const Request &request, const HttpResponse &response) override {
    const std::lock_guard lock(m_mutex);
    m_savedTypes.push_back(request.type);
    if (const auto key = keyOf(request); key && worthKeeping(request.type, response)) {
      m_saved[*key] = response;
      m_savedOrder[*key] = nextWriteOrder();
    }
  }

  std::optional<int64_t> savedOrder(const Request &request) const override {
    const std::lock_guard lock(m_mutex);
    const auto key = keyOf(request);
    if (!key) {
      return std::nullopt;
    }
    const auto it = m_savedOrder.find(*key);
    return it == m_savedOrder.end() ? std::nullopt : std::optional(it->second);
  }

  std::optional<SavedSession> latestSession(const std::string &, unsigned) const override { return std::nullopt; }

  std::optional<HttpResponse> getResponse(const Request &request) const override {
    const std::lock_guard lock(m_mutex);
    const auto key = keyOf(request);
    if (!key) {
      return std::nullopt;
    }
    const auto it = m_saved.find(*key);
    return it == m_saved.end() ? std::nullopt : std::optional(it->second);
  }

  HttpResponse createLoginResponse(const std::string &username, const std::string &token) const override {
    const std::lock_guard lock(m_mutex);
    m_loginReplays.emplace_back(username, token);

    const auto it = m_saved.find(Key{RequestType::Login, lowercase(username), {}});
    if (it == m_saved.end()) {
      return {RC_API_SERVER_RESPONSE_CLIENT_ERROR, "Not signed in on this device"};
    }

    auto body = nlohmann::json::parse(it->second.body);
    body["Token"] = token;
    return {200, body.dump()};
  }

  [[nodiscard]] std::optional<Scores> scoresOf(const std::string &username) const override {
    const std::lock_guard lock(m_mutex);
    const auto it = m_saved.find(Key{RequestType::Login, lowercase(username), {}});
    if (it == m_saved.end()) {
      return std::nullopt;
    }

    const auto body = nlohmann::json::parse(it->second.body);
    return Scores{.hardcore = body.value("Score", int64_t{0}), .softcore = body.value("SoftcoreScore", int64_t{0})};
  }

  [[nodiscard]] std::vector<RequestType> savedTypes() const {
    const std::lock_guard lock(m_mutex);
    return m_savedTypes;
  }

  [[nodiscard]] std::vector<std::pair<std::string, std::string>> loginReplays() const {
    const std::lock_guard lock(m_mutex);
    return m_loginReplays;
  }

private:
  using Key = std::tuple<RequestType, std::string, std::string>;

  static std::string lowercase(std::string text) {
    std::ranges::transform(text, text.begin(), [](const unsigned char c) { return std::tolower(c); });
    return text;
  }

  static std::optional<Key> keyOf(const Request &request) {
    const auto params = parseForm(request.body);
    const auto param = [&params](const std::string &name) {
      const auto it = params.find(name);
      return it == params.end() ? std::string{} : it->second;
    };

    switch (request.type) {
    case RequestType::Login:
      return Key{request.type, lowercase(param("u")), {}};
    case RequestType::AchievementSets:
      return Key{request.type, {}, param("m")};
    case RequestType::StartSession:
      return Key{request.type, lowercase(param("u")), param("m")};
    default:
      return std::nullopt;
    }
  }

  static bool worthKeeping(const RequestType type, const HttpResponse &response) {
    const auto body = nlohmann::json::parse(response.body, nullptr, false);
    if (body.is_discarded()) {
      return false;
    }
    if (response.status == 200 && body.value("Success", false)) {
      return true;
    }
    return type == RequestType::AchievementSets && body.value("Code", std::string{}) == "not_found";
  }

  mutable std::mutex m_mutex;
  std::map<Key, HttpResponse> m_saved;
  std::map<Key, int64_t> m_savedOrder;
  std::vector<RequestType> m_savedTypes;
  mutable std::vector<std::pair<std::string, std::string>> m_loginReplays;
};

} // namespace firelight::achievements

#pragma once

#include "fake_ra_server.hpp"

#include <algorithm>
#include <cctype>
#include <cstdint>
#include <mutex>
#include <optional>
#include <request.hpp>
#include <set>
#include <unlock_log.hpp>
#include <utility>
#include <vector>

namespace firelight::achievements {

class FakeUnlockLog final : public IUnlockLog {
public:
  std::optional<int64_t> record(const Request &request, int64_t) override {
    const std::lock_guard lock(m_mutex);
    m_recorded.push_back(request.body);
    return static_cast<int64_t>(m_recorded.size());
  }

  bool recordResult(const int64_t entryId, const HttpResponse &response) override {
    const std::lock_guard lock(m_mutex);
    m_results.emplace_back(entryId, response);
    return true;
  }

  std::vector<LoggedUnlock> unlocksOf(const std::string &username) const override {
    const std::lock_guard lock(m_mutex);
    std::vector<LoggedUnlock> unlocks;
    for (size_t i = 0; i < m_recorded.size(); ++i) {
      auto params = parseForm(m_recorded[i]);
      if (lowercase(params["u"]) != lowercase(username)) {
        continue;
      }
      const auto id = static_cast<int64_t>(i + 1);
      unlocks.push_back({.id = id,
                         .achievementId = static_cast<uint32_t>(std::stoul(params["a"])),
                         .fileHash = params["m"],
                         .hardcore = params["h"] == "1",
                         .demoted = m_demoted.contains(id),
                         .sent = std::ranges::contains(m_results, id, &std::pair<int64_t, HttpResponse>::first)});
    }
    return unlocks;
  }

  std::vector<LoggedUnlock> unsentOf(const std::string &username) const override {
    auto unlocks = unlocksOf(username);
    std::erase_if(unlocks, [](const LoggedUnlock &unlock) { return unlock.sent; });
    return unlocks;
  }

  unsigned unconfirmedHardcoreIn(int64_t) const override { return 0; }

  void demote(int64_t) override {}

  void demoteAll() override {
    const std::lock_guard lock(m_mutex);
    for (size_t i = 0; i < m_recorded.size(); ++i) {
      m_demoted.insert(static_cast<int64_t>(i + 1));
    }
  }

  [[nodiscard]] std::vector<std::string> recorded() const {
    const std::lock_guard lock(m_mutex);
    return m_recorded;
  }

  [[nodiscard]] std::vector<std::pair<int64_t, HttpResponse>> results() const {
    const std::lock_guard lock(m_mutex);
    return m_results;
  }

private:
  static std::string lowercase(std::string text) {
    std::ranges::transform(text, text.begin(), [](const unsigned char c) { return std::tolower(c); });
    return text;
  }

  mutable std::mutex m_mutex;
  std::vector<std::string> m_recorded;
  std::vector<std::pair<int64_t, HttpResponse>> m_results;
  std::set<int64_t> m_demoted;
};

} // namespace firelight::achievements

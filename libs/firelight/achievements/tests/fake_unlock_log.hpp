#pragma once

#include "fake_ra_server.hpp"
#include "write_order.hpp"

#include <algorithm>
#include <cctype>
#include <chrono>
#include <cstdint>
#include <map>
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
    m_unlockedAt.push_back(now());
    return static_cast<int64_t>(m_recorded.size());
  }

  bool recordResult(const int64_t entryId, const HttpResponse &response) override {
    const std::lock_guard lock(m_mutex);
    m_results.emplace_back(entryId, response);
    if (m_unsettled) {
      return false;
    }
    m_sentOrder[entryId] = nextWriteOrder();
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
      const auto sentOrder = m_sentOrder.find(id);
      unlocks.push_back({.id = id,
                         .achievementId = static_cast<uint32_t>(std::stoul(params["a"])),
                         .contentHash = params["m"],
                         .hardcore = params["h"] == "1",
                         .demoted = m_demoted.contains(id),
                         .sent = sentOrder != m_sentOrder.end(),
                         .sentOrder = sentOrder == m_sentOrder.end() ? 0 : sentOrder->second,
                         .unlockedAt = m_unlockedAt[i]});
    }
    return unlocks;
  }

  std::vector<LoggedUnlock> unsentOf(const std::string &username) const override {
    {
      const std::lock_guard lock(m_mutex);
      ++m_unsentReads;
    }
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

  bool saveProgress(const std::string &, const std::map<uint32_t, Progress> &) override { return true; }

  void leaveUnsettled(const bool unsettled) {
    const std::lock_guard lock(m_mutex);
    m_unsettled = unsettled;
  }

  void backdate(const int64_t entryId, const int64_t seconds) {
    const std::lock_guard lock(m_mutex);
    m_unlockedAt.at(static_cast<size_t>(entryId - 1)) -= seconds;
  }

  [[nodiscard]] unsigned unsentReads() const {
    const std::lock_guard lock(m_mutex);
    return m_unsentReads;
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
  static int64_t now() {
    return std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch())
        .count();
  }

  static std::string lowercase(std::string text) {
    std::ranges::transform(text, text.begin(), [](const unsigned char c) { return std::tolower(c); });
    return text;
  }

  mutable std::mutex m_mutex;
  std::vector<std::string> m_recorded;
  std::vector<int64_t> m_unlockedAt;
  std::map<int64_t, int64_t> m_sentOrder;
  std::vector<std::pair<int64_t, HttpResponse>> m_results;
  std::set<int64_t> m_demoted;
  bool m_unsettled = false;
  mutable unsigned m_unsentReads = 0;
};

} // namespace firelight::achievements

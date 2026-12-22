#pragma once

#include <firelight/achievements/credential_store.hpp>

#include <mutex>

namespace firelight::achievements {

class FakeCredentialStore final : public ICredentialStore {
public:
  [[nodiscard]] std::optional<Credentials> loadCredentials() const override {
    const std::lock_guard lock(m_mutex);
    return m_credentials;
  }

  void saveCredentials(const Credentials &credentials) override {
    const std::lock_guard lock(m_mutex);
    m_credentials = credentials;
  }

  void clearCredentials() override {
    const std::lock_guard lock(m_mutex);
    m_credentials.reset();
  }

private:
  mutable std::mutex m_mutex;
  std::optional<Credentials> m_credentials;
};

} // namespace firelight::achievements

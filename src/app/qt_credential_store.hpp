#pragma once
#include <firelight/achievements/credential_store.hpp>

#include <QSettings>

namespace firelight::achievements {

class QtCredentialStore final : public ICredentialStore {
public:
  QtCredentialStore() = default;
  [[nodiscard]] std::optional<Credentials> loadCredentials() const override;
  void saveCredentials(const Credentials &credentials) override;
  void clearCredentials() override;
};

} // namespace firelight::achievements
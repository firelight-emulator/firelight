#pragma once

#include <memory>
#include <optional>
#include <string>

namespace firelight::achievements {

struct Credentials {
  std::string username;
  std::string token;
};

class ICredentialStore {
public:
  virtual ~ICredentialStore() = default;

  [[nodiscard]] virtual std::optional<Credentials> loadCredentials() const = 0;
  virtual void saveCredentials(const Credentials &credentials) = 0;
  virtual void clearCredentials() = 0;
};

}
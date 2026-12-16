#pragma once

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

  [[nodiscard]] virtual std::optional<Credentials> load() const = 0;
  virtual void save(const Credentials &credentials) = 0;
  virtual void clear() = 0;
};

}
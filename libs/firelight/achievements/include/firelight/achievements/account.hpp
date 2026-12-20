#pragma once
#include "types.hpp"

#include <expected>
#include <functional>
#include <string>

namespace firelight::achievements {

enum class SignInError { WrongPassword, ExpiredToken, AccessDenied, Offline, ServerError, Unknown };

class IAccount {
public:
  virtual ~IAccount() = default;

  /// Only needed when signing in with password. Token sign in is automatic
  virtual void signIn(const std::string &username, const std::string &password,
                      std::function<void(std::expected<UserProfile, SignInError>)> done) = 0;
  virtual void signOut() = 0;
  [[nodiscard]] virtual std::optional<UserProfile> user() const = 0;
};

}
#pragma once

#include "request.hpp"

#include <cstdint>
#include <optional>

namespace firelight::achievements {

class IReplyCache {
public:
  virtual ~IReplyCache() = default;

  virtual void saveResponse(const Request &request, const HttpResponse &response) = 0;
  virtual std::optional<HttpResponse> getResponse(const Request &request) const = 0;

  /// When the saved reply arrived, in Unix seconds
  [[nodiscard]] virtual std::optional<int64_t> savedAt(const Request &request) const = 0;

  virtual HttpResponse createLoginResponse(const std::string &username, const std::string &token) const = 0;
};

} // namespace firelight::achievements
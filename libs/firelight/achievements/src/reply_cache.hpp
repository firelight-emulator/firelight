#pragma once

#include "request.hpp"

#include <optional>

namespace firelight::achievements {

class IReplyCache {
public:
  virtual ~IReplyCache() = default;

  virtual void saveResponse(const Request &request, const HttpResponse &response) = 0;
  virtual std::optional<HttpResponse> getResponse(const Request &request) const = 0;
  virtual HttpResponse createLoginResponse(const std::string &username, const std::string &token) const = 0;
};

} // namespace firelight::achievements
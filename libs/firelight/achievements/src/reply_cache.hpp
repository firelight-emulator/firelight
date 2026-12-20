#pragma once

#include "request.hpp"

#include <cstdint>
#include <optional>

namespace firelight::achievements {

struct Scores {
  int64_t hardcore = 0;
  int64_t softcore = 0;
};

class IReplyCache {
public:
  virtual ~IReplyCache() = default;

  virtual void saveResponse(const Request &request, const HttpResponse &response) = 0;
  virtual std::optional<HttpResponse> getResponse(const Request &request) const = 0;

  [[nodiscard]] virtual std::optional<int64_t> savedOrder(const Request &request) const = 0;

  virtual HttpResponse createLoginResponse(const std::string &username, const std::string &token) const = 0;

  [[nodiscard]] virtual std::optional<Scores> scoresOf(const std::string &username) const = 0;
};

} // namespace firelight::achievements
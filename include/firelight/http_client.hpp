#pragma once

#include <string>

namespace firelight {

struct HttpResponse {
  int status = 0;
  std::string body;
};

class IHttpClient {
public:
  virtual ~IHttpClient() = default;

  /// Blocks!
  virtual HttpResponse post(const std::string &url, const std::string &body, const std::string &contentType,
                            const std::string &userAgent) = 0;
};

}
#pragma once
#include <firelight/http_client.hpp>

namespace firelight {

class CprHttpClient final : public IHttpClient {
public:
  explicit CprHttpClient(int timeoutMillis = 5000, int connectTimeoutMillis = 3000);

  HttpResponse post(const std::string &url, const std::string &body, const std::string &contentType,
                    const std::string &userAgent) override;

private:
  int m_timeoutMillis;
  int m_connectTimeoutMillis;
};

} // firelight
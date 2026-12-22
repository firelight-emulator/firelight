#include "cpr_http_client.hpp"

#include <cpr/api.h>
#include <cpr/cprtypes.h>

namespace firelight {

CprHttpClient::CprHttpClient(const int timeoutMillis, const int connectTimeoutMillis)
    : m_timeoutMillis(timeoutMillis), m_connectTimeoutMillis(connectTimeoutMillis) {}

HttpResponse CprHttpClient::post(const std::string &url, const std::string &body, const std::string &contentType,
                                 const std::string &userAgent) {
  const auto headers =
      cpr::Header{{"User-Agent", userAgent}, {"Content-Type", contentType}};

  const auto response = Post(cpr::Url{url}, headers, cpr::Timeout(m_timeoutMillis), cpr::ConnectTimeout(m_connectTimeoutMillis), cpr::Body{body});

  if (response.error) {
    return {};
  }

  return HttpResponse{
      .status = static_cast<int>(response.status_code),
      .body = response.text
  };
}
} // firelight
//
// Created by alexs on 12/21/2026.
//

#include "cpr_http_client.hpp"

#include <cpr/api.h>
#include <cpr/cprtypes.h>

namespace firelight {
HttpResponse CprHttpClient::post(const std::string &url, const std::string &body, const std::string &contentType,
                                 const std::string &userAgent) {
  const auto headers =
      cpr::Header{{"User-Agent", userAgent}, {"Content-Type", contentType}};

  const auto response = Post(cpr::Url{url}, headers, cpr::Body{body});

  return HttpResponse{
      .status = static_cast<int>(response.status_code),
      .body = response.text
  };
}
} // firelight
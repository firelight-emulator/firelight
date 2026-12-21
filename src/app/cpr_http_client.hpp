#pragma once
#include <firelight/http_client.hpp>

namespace firelight {

class CprHttpClient final : public IHttpClient {
public:
  HttpResponse post(const std::string &url, const std::string &body, const std::string &contentType,
                    const std::string &userAgent) override;
};

} // firelight
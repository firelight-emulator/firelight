#pragma once
#include <firelight/http_client.hpp>

namespace firelight::achievements {

class RcheevosGateway {
public:
  explicit RcheevosGateway(IHttpClient &httpClient);

  bool startedOffline() const;

private:
  IHttpClient *m_httpClient;

};

} // namespace firelight::achievements
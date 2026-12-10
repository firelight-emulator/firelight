#pragma once

#include <firelight/settings/core_option.hpp>

#include <string>
#include <vector>

namespace firelight::settings {

// Persists the core options after a core is loaded so that you can change them outside a game :)
class ICoreOptionRepository {
public:
  virtual ~ICoreOptionRepository() = default;

  virtual void upsertCoreOptions(const std::string &coreName, const std::vector<CoreOption> &options) = 0;

  [[nodiscard]] virtual std::vector<CoreOption> getCoreOptions(const std::string &coreName) = 0;
};

} // namespace firelight::settings

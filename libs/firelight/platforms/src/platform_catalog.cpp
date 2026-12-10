#include "platform_service.hpp"

#include <firelight/platforms/platform_catalog.hpp>

namespace firelight::platforms {

namespace {
const PlatformService &service() {
  static const PlatformService INSTANCE;
  return INSTANCE;
}
}

const Platform *getPlatform(const unsigned id) {
  return service().getPlatform(id);
}

std::span<const Platform> listPlatforms() {
  return service().listPlatforms();
}

const ControllerType *findControllerType(const ControllerTypeId &id) { return service().findControllerType(id); }

std::span<const ControllerType> controllerTypes() { return service().controllerTypes(); }

int platformIdForExtension(const std::string &extension) {
  return service().platformIdForExtension(extension);
}

int platformIdForRcConsole(const int rcConsoleId) { return service().platformIdForRcConsole(rcConsoleId); }

int rcConsoleIdForPlatform(const int platformId) {
  return PlatformService::rcConsoleForPlatform(platformId);
}
} // namespace firelight::platforms
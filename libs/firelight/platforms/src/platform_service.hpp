#pragma once

#include <firelight/platforms/platform.hpp>

#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace firelight::platforms {

class PlatformService {
public:
  PlatformService();
  PlatformService(PlatformService const &) = delete;

  [[nodiscard]] const Platform *getPlatform(unsigned id) const;
  [[nodiscard]] std::span<const Platform> listPlatforms() const;
  [[nodiscard]] const ControllerType *findControllerType(const ControllerTypeId &id) const;
  [[nodiscard]] std::span<const ControllerType> controllerTypes() const;
  [[nodiscard]] int platformIdForExtension(const std::string &extension) const;
  [[nodiscard]] int platformIdForRcConsole(int rcConsoleId) const;

  /// @param platformId The platform ID to look up
  /// @return The RetroAchievements console ID this platform maps to, or RC_CONSOLE_UNKNOWN if it maps to none
  ///
  /// Static because it reads a compile-time table and needs no instance. Callers that hash content
  /// reach it without holding a service
  [[nodiscard]] static int rcConsoleForPlatform(int platformId);

private:
  void buildExtensionIndex();
  void buildControllerTypes();

  std::vector<Platform> m_platforms;
  std::vector<ControllerType> m_controllerTypes;
  std::unordered_map<std::string, int> m_platformIdByExtension;
};

} // namespace firelight::platforms

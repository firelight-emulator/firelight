#pragma once

#include <firelight/platforms/controller_type.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <vector>

namespace firelight::controls {

struct PortAssignment {
  std::optional<platforms::ControllerTypeId> type; /// If empty then nothing is plugged in
  bool operator==(const PortAssignment &) const = default;
};

/// Which console controller is in each port from the emulator's perspective
struct PortSetup {
  std::vector<PortAssignment> ports;
};

class IPortSetupSource {
public:
  virtual ~IPortSetupSource() = default;

  [[nodiscard]] virtual std::shared_ptr<const PortSetup> getCurrent() const = 0;
};

} // namespace firelight::controls

#pragma once
#include "port_setup.hpp"

namespace firelight::controls {
class FixedPortSetupSource final : public IPortSetupSource {
public:
  explicit FixedPortSetupSource(PortSetup setup) : m_setup(std::make_shared<const PortSetup>(std::move(setup))) {}
  void set(PortSetup setup) { m_setup = std::make_shared<const PortSetup>(std::move(setup)); }
  [[nodiscard]] std::shared_ptr<const PortSetup> getCurrent() const override { return m_setup; }
private:
  std::shared_ptr<const PortSetup> m_setup;
};
}
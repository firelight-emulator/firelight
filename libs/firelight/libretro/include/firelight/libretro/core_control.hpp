#pragma once

namespace firelight::libretro {

class ICoreControl {
public:
  virtual ~ICoreControl() = default;
  virtual void setControllerPortDevice(unsigned port, unsigned device) = 0;
};

} // namespace firelight::libretro

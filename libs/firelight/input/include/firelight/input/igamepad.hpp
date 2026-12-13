#pragma once
#include <firelight/input/device_identifier.hpp>
#include <firelight/input/gamepad_input.hpp>
#include <firelight/input/gamepad_type.hpp>
#include <firelight/input/input_suppressor.hpp>
#include <firelight/libretro/retropad.hpp>

#include <cstdint>
#include <memory>
#include <optional>
#include <string>

namespace firelight::input {
class GamepadProfile;

class IGamepad : public libretro::IRetroPad {
public:
  // The inputs this device is withholding from the game because a shortcut is
  // using them
  void suppress(const int code) { m_suppressor.suppress(code); }

  void unsuppress(const int code) { m_suppressor.release(code); }

  [[nodiscard]] bool isSuppressed(const int code) const { return m_suppressor.isSuppressed(code); }

  void clearSuppressed() { m_suppressor.clear(); }

  virtual std::shared_ptr<GamepadProfile> getProfile() const = 0;

  virtual void setProfile(const std::shared_ptr<GamepadProfile> &profile) = 0;

  [[nodiscard]] int getProfileId() const;

  virtual int16_t evaluateRawInput(GamepadInput input) const = 0;

  [[nodiscard]] virtual int16_t readPhysical(GamepadInput input) const = 0;

  virtual std::string getName() const = 0;

  virtual int getPlayerIndex() const = 0;

  virtual void setPlayerIndex(int playerIndex) = 0;

  virtual int getInstanceId() const = 0;

  virtual bool isWired() const = 0;

  virtual GamepadType getType() const = 0;

  virtual DeviceType getDeviceType() const = 0;

  virtual bool disconnect() = 0;

  virtual DeviceIdentifier getDeviceIdentifier() const = 0;

  virtual void setRumbleScale(int percent) {}

  virtual void setRumble(uint16_t strong, uint16_t weak) {}

  virtual void setLightColor(std::optional<uint32_t> rgb) {}

private:
  InputSuppressor m_suppressor;
};
} // namespace firelight::input

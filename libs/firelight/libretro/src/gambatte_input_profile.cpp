#include <firelight/libretro/gambatte_input_profile.hpp>

#include <string>

namespace firelight::libretro {
namespace {

Encoding button(const std::string &control, const unsigned joypadId) {
  return {{control}, controls::Part::Value, {RETRO_DEVICE_JOYPAD, 0, joypadId}};
}

PortDevice pad(const std::string &type) {
  return {.type = {type},
          .retroDevice = RETRO_DEVICE_JOYPAD,
          .ports = {0},
          .encodings = {button("a", RETRO_DEVICE_ID_JOYPAD_A), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                        button("start", RETRO_DEVICE_ID_JOYPAD_START), button("select", RETRO_DEVICE_ID_JOYPAD_SELECT),
                        button("dpad_up", RETRO_DEVICE_ID_JOYPAD_UP), button("dpad_down", RETRO_DEVICE_ID_JOYPAD_DOWN),
                        button("dpad_left", RETRO_DEVICE_ID_JOYPAD_LEFT),
                        button("dpad_right", RETRO_DEVICE_ID_JOYPAD_RIGHT)}};
}

} // namespace

CoreInputProfile gambatteInputProfile() { return {.devices = {pad("gb.builtin"), pad("gbc.builtin")}}; }

} // namespace firelight::libretro

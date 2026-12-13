#include <firelight/libretro/core_input_profiles.hpp>

#include <map>
#include <string>
#include <utility>
#include <vector>

namespace firelight::libretro {
namespace {

Encoding button(const std::string &control, const unsigned joypadId) {
  return {{control}, controls::Part::Value, {RETRO_DEVICE_JOYPAD, 0, joypadId}};
}

std::vector<Encoding> withDpad(std::vector<Encoding> encodings) {
  encodings.push_back(button("dpad_up", RETRO_DEVICE_ID_JOYPAD_UP));
  encodings.push_back(button("dpad_down", RETRO_DEVICE_ID_JOYPAD_DOWN));
  encodings.push_back(button("dpad_left", RETRO_DEVICE_ID_JOYPAD_LEFT));
  encodings.push_back(button("dpad_right", RETRO_DEVICE_ID_JOYPAD_RIGHT));
  return encodings;
}

PortDevice pad(const std::string &type, std::vector<unsigned> ports, std::vector<Encoding> encodings) {
  return {.type = {type}, .retroDevice = RETRO_DEVICE_JOYPAD, .ports = std::move(ports), .encodings = std::move(encodings)};
}

std::vector<Encoding> nintendoHandheld() {
  return withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_A), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                   button("start", RETRO_DEVICE_ID_JOYPAD_START), button("select", RETRO_DEVICE_ID_JOYPAD_SELECT)});
}

std::vector<Encoding> segaTwoButton(const std::string &startControl) {
  return withDpad({button("1", RETRO_DEVICE_ID_JOYPAD_B), button("2", RETRO_DEVICE_ID_JOYPAD_A),
                   button(startControl, RETRO_DEVICE_ID_JOYPAD_START)});
}

CoreInputProfile mgbaInputProfile() {
  auto encodings = nintendoHandheld();
  encodings.push_back(button("l", RETRO_DEVICE_ID_JOYPAD_L));
  encodings.push_back(button("r", RETRO_DEVICE_ID_JOYPAD_R));
  return {.devices = {pad("gba.pad", {0}, std::move(encodings))}};
}

CoreInputProfile fceummInputProfile() {
  return {.devices = {pad("nes.pad", {0, 1}, nintendoHandheld())}};
}

CoreInputProfile snes9xInputProfile() {
  auto encodings = nintendoHandheld();
  encodings.push_back(button("x", RETRO_DEVICE_ID_JOYPAD_X));
  encodings.push_back(button("y", RETRO_DEVICE_ID_JOYPAD_Y));
  encodings.push_back(button("l", RETRO_DEVICE_ID_JOYPAD_L));
  encodings.push_back(button("r", RETRO_DEVICE_ID_JOYPAD_R));
  return {.devices = {pad("snes.pad", {0, 1}, std::move(encodings))}};
}

CoreInputProfile genesisPlusGxInputProfile() {
  const auto sixButton =
      withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_Y), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                button("c", RETRO_DEVICE_ID_JOYPAD_A), button("x", RETRO_DEVICE_ID_JOYPAD_L),
                button("y", RETRO_DEVICE_ID_JOYPAD_X), button("z", RETRO_DEVICE_ID_JOYPAD_R),
                button("mode", RETRO_DEVICE_ID_JOYPAD_SELECT), button("start", RETRO_DEVICE_ID_JOYPAD_START)});

  return {.devices = {pad("md.pad6", {0, 1}, sixButton), pad("sms.pad", {0, 1}, segaTwoButton("pause")),
                      pad("sg.pad", {0, 1}, segaTwoButton("pause")),
                      pad("gg.pad", {0}, segaTwoButton("start"))}};
}

CoreInputProfile supergrafxInputProfile() {
  return {.devices = {pad("pce.pad6", {0, 1, 2, 3, 4},
                          withDpad({button("i", RETRO_DEVICE_ID_JOYPAD_A), button("ii", RETRO_DEVICE_ID_JOYPAD_B),
                                    button("iii", RETRO_DEVICE_ID_JOYPAD_Y), button("iv", RETRO_DEVICE_ID_JOYPAD_X),
                                    button("v", RETRO_DEVICE_ID_JOYPAD_L), button("vi", RETRO_DEVICE_ID_JOYPAD_R),
                                    button("mode", RETRO_DEVICE_ID_JOYPAD_L2),
                                    button("run", RETRO_DEVICE_ID_JOYPAD_START),
                                    button("select", RETRO_DEVICE_ID_JOYPAD_SELECT)}))}};
}

// The horizontal mapping. With the core's default wswan_rotate_keymap ("auto"), the core reads the same RetroPad
// buttons as other console buttons while the screen is turned, which the ws.pad labels spell out
CoreInputProfile wonderSwanInputProfile() {
  return {.devices = {pad("ws.pad", {0},
                          {button("x1", RETRO_DEVICE_ID_JOYPAD_UP), button("x2", RETRO_DEVICE_ID_JOYPAD_RIGHT),
                           button("x3", RETRO_DEVICE_ID_JOYPAD_DOWN), button("x4", RETRO_DEVICE_ID_JOYPAD_LEFT),
                           button("y1", RETRO_DEVICE_ID_JOYPAD_R2), button("y2", RETRO_DEVICE_ID_JOYPAD_R),
                           button("y3", RETRO_DEVICE_ID_JOYPAD_L2), button("y4", RETRO_DEVICE_ID_JOYPAD_L),
                           button("a", RETRO_DEVICE_ID_JOYPAD_A), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                           button("vertical_x1", RETRO_DEVICE_ID_JOYPAD_Y),
                           button("vertical_x2", RETRO_DEVICE_ID_JOYPAD_X),
                           button("start", RETRO_DEVICE_ID_JOYPAD_START),
                           button("rotate", RETRO_DEVICE_ID_JOYPAD_SELECT)})}};
}

CoreInputProfile neoGeoPocketInputProfile() {
  return {.devices = {pad("ngp.pad", {0},
                          withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_B), button("b", RETRO_DEVICE_ID_JOYPAD_A),
                                    button("option", RETRO_DEVICE_ID_JOYPAD_START)}))}};
}

CoreInputProfile pokemonMiniInputProfile() {
  return {.devices = {pad("pkmn.pad", {0},
                          withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_A), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                                    button("c", RETRO_DEVICE_ID_JOYPAD_R), button("shake", RETRO_DEVICE_ID_JOYPAD_L),
                                    button("power", RETRO_DEVICE_ID_JOYPAD_SELECT)}))}};
}

} // namespace

CoreInputProfile gambatteInputProfile() {
  return {.devices = {pad("gb.builtin", {0}, nintendoHandheld()), pad("gbc.builtin", {0}, nintendoHandheld())}};
}

std::optional<CoreInputProfile> inputProfileForCore(const std::string_view coreName) {
  static const std::map<std::string_view, CoreInputProfile (*)()> PROFILES = {
      {"gambatte_libretro", gambatteInputProfile},
      {"mgba_libretro", mgbaInputProfile},
      {"fceumm_libretro", fceummInputProfile},
      {"snes9x_libretro", snes9xInputProfile},
      {"genesis_plus_gx_libretro", genesisPlusGxInputProfile},
      {"mednafen_supergrafx_libretro", supergrafxInputProfile},
      {"mednafen_wswan_libretro", wonderSwanInputProfile},
      {"mednafen_ngp_libretro", neoGeoPocketInputProfile},
      {"pokemini_libretro", pokemonMiniInputProfile},
  };

  const auto it = PROFILES.find(coreName);
  return it == PROFILES.end() ? std::nullopt : std::optional(it->second());
}

} // namespace firelight::libretro

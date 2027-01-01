#include <firelight/libretro/core_input_profiles.hpp>

#include <algorithm>
#include <iterator>
#include <map>
#include <string>
#include <utility>
#include <vector>

namespace firelight::libretro {
namespace {

Encoding button(const std::string &control, const unsigned joypadId) {
  return {{control}, controls::Part::Value, {RETRO_DEVICE_JOYPAD, 0, joypadId}};
}

std::vector<Encoding> stick(const std::string &control, const unsigned analogIndex) {
  return {{{control}, controls::Part::X, {RETRO_DEVICE_ANALOG, analogIndex, RETRO_DEVICE_ID_ANALOG_X}},
          {{control}, controls::Part::Y, {RETRO_DEVICE_ANALOG, analogIndex, RETRO_DEVICE_ID_ANALOG_Y}}};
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

Encoding gunButton(const std::string &control, const unsigned lightgunId) {
  return {{control}, controls::Part::Value, {RETRO_DEVICE_LIGHTGUN, 0, lightgunId}};
}

PortDevice gun(const std::string &type, const unsigned retroDevice, std::vector<unsigned> ports,
               std::vector<Encoding> buttons) {
  buttons.push_back({{"aim"}, controls::Part::X, {RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X}});
  buttons.push_back({{"aim"}, controls::Part::Y, {RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y}});
  buttons.push_back(
      {{"aim"}, controls::Part::OnScreen, {RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN}, true});
  return {.type = {type}, .retroDevice = retroDevice, .ports = std::move(ports), .encodings = std::move(buttons)};
}

Encoding mouseButton(const std::string &control, const unsigned mouseId) {
  return {{control}, controls::Part::Value, {RETRO_DEVICE_MOUSE, 0, mouseId}};
}

PortDevice mouse(const std::string &type, std::vector<Encoding> buttons) {
  buttons.push_back({{"motion"}, controls::Part::X, {RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X}});
  buttons.push_back({{"motion"}, controls::Part::Y, {RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_Y}});
  buttons.push_back(mouseButton("left", RETRO_DEVICE_ID_MOUSE_LEFT));
  buttons.push_back(mouseButton("right", RETRO_DEVICE_ID_MOUSE_RIGHT));
  return {.type = {type}, .retroDevice = RETRO_DEVICE_MOUSE, .ports = {0, 1}, .encodings = std::move(buttons)};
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
  return {.devices = {pad("nes.pad", {0, 1}, nintendoHandheld()),
                      gun("nes.zapper", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_MOUSE, 0), {0, 1},
                          {gunButton("trigger", RETRO_DEVICE_ID_LIGHTGUN_TRIGGER)})},
          .pinnedOptions = {{"fceumm_zapper_mode", "clightgun"}}};
}

CoreInputProfile snes9xInputProfile() {
  auto encodings = nintendoHandheld();
  encodings.push_back(button("x", RETRO_DEVICE_ID_JOYPAD_X));
  encodings.push_back(button("y", RETRO_DEVICE_ID_JOYPAD_Y));
  encodings.push_back(button("l", RETRO_DEVICE_ID_JOYPAD_L));
  encodings.push_back(button("r", RETRO_DEVICE_ID_JOYPAD_R));
  return {.devices = {pad("snes.pad", {0, 1}, std::move(encodings)), mouse("snes.mouse", {}),
                      gun("snes.super_scope", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0), {1},
                          {gunButton("fire", RETRO_DEVICE_ID_LIGHTGUN_TRIGGER),
                           gunButton("cursor", RETRO_DEVICE_ID_LIGHTGUN_CURSOR),
                           gunButton("turbo", RETRO_DEVICE_ID_LIGHTGUN_TURBO),
                           gunButton("pause", RETRO_DEVICE_ID_LIGHTGUN_START)})},
          .pinnedOptions = {{"snes9x_lightgun_mode", "Lightgun"}}};
}

CoreInputProfile genesisPlusGxInputProfile() {
  const auto sixButton =
      withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_Y), button("b", RETRO_DEVICE_ID_JOYPAD_B),
                button("c", RETRO_DEVICE_ID_JOYPAD_A), button("x", RETRO_DEVICE_ID_JOYPAD_L),
                button("y", RETRO_DEVICE_ID_JOYPAD_X), button("z", RETRO_DEVICE_ID_JOYPAD_R),
                button("mode", RETRO_DEVICE_ID_JOYPAD_SELECT), button("start", RETRO_DEVICE_ID_JOYPAD_START)});

  return {.devices = {pad("md.pad6", {0, 1}, sixButton), pad("sms.pad", {0, 1}, segaTwoButton("pause")),
                      pad("sg.pad", {0, 1}, segaTwoButton("pause")),
                      pad("gg.pad", {0}, segaTwoButton("start")),
                      gun("sms.light_phaser", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0), {0, 1},
                          {gunButton("trigger", RETRO_DEVICE_ID_LIGHTGUN_TRIGGER)}),
                      gun("md.menacer", RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 1), {1},
                          {gunButton("trigger", RETRO_DEVICE_ID_LIGHTGUN_TRIGGER),
                           gunButton("b", RETRO_DEVICE_ID_LIGHTGUN_AUX_A), gunButton("c", RETRO_DEVICE_ID_LIGHTGUN_AUX_B),
                           gunButton("start", RETRO_DEVICE_ID_LIGHTGUN_START)}),
                      mouse("md.mouse", {mouseButton("middle", RETRO_DEVICE_ID_MOUSE_WHEELDOWN),
                                         mouseButton("start", RETRO_DEVICE_ID_MOUSE_MIDDLE)})},
          .pinnedOptions = {{"genesis_plus_gx_gun_input", "lightgun"}}};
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

CoreInputProfile mupen64plusInputProfile() {
  auto encodings = withDpad({button("a", RETRO_DEVICE_ID_JOYPAD_B), button("b", RETRO_DEVICE_ID_JOYPAD_Y),
                             button("z", RETRO_DEVICE_ID_JOYPAD_L2), button("l", RETRO_DEVICE_ID_JOYPAD_SELECT),
                             button("r", RETRO_DEVICE_ID_JOYPAD_R2), button("start", RETRO_DEVICE_ID_JOYPAD_START),
                             button("c_up", RETRO_DEVICE_ID_JOYPAD_X), button("c_down", RETRO_DEVICE_ID_JOYPAD_A),
                             button("c_left", RETRO_DEVICE_ID_JOYPAD_L), button("c_right", RETRO_DEVICE_ID_JOYPAD_R)});
  std::ranges::move(stick("stick", RETRO_DEVICE_INDEX_ANALOG_LEFT), std::back_inserter(encodings));

  return {.devices = {pad("n64.pad", {0, 1, 2, 3}, std::move(encodings))},
          .pinnedOptions = {{"mupen64plus-alt-map", "True"},
                            {"mupen64plus-astick-deadzone", "0"},
                            {"mupen64plus-astick-sensitivity", "100"}}};
}

CoreInputProfile ppssppInputProfile() {
  auto encodings =
      withDpad({button("cross", RETRO_DEVICE_ID_JOYPAD_B), button("circle", RETRO_DEVICE_ID_JOYPAD_A),
                button("triangle", RETRO_DEVICE_ID_JOYPAD_X), button("square", RETRO_DEVICE_ID_JOYPAD_Y),
                button("l", RETRO_DEVICE_ID_JOYPAD_L), button("r", RETRO_DEVICE_ID_JOYPAD_R),
                button("start", RETRO_DEVICE_ID_JOYPAD_START), button("select", RETRO_DEVICE_ID_JOYPAD_SELECT)});
  std::ranges::move(stick("stick", RETRO_DEVICE_INDEX_ANALOG_LEFT), std::back_inserter(encodings));
  return {.devices = {pad("psp.pad", {0}, std::move(encodings))}};
}

CoreInputProfile melonDsDsInputProfile() {
  auto encodings = withDpad(
      {button("a", RETRO_DEVICE_ID_JOYPAD_A), button("b", RETRO_DEVICE_ID_JOYPAD_B),
       button("x", RETRO_DEVICE_ID_JOYPAD_X), button("y", RETRO_DEVICE_ID_JOYPAD_Y),
       button("l", RETRO_DEVICE_ID_JOYPAD_L), button("r", RETRO_DEVICE_ID_JOYPAD_R),
       button("start", RETRO_DEVICE_ID_JOYPAD_START), button("select", RETRO_DEVICE_ID_JOYPAD_SELECT),
       button("mic", RETRO_DEVICE_ID_JOYPAD_L2), button("lid", RETRO_DEVICE_ID_JOYPAD_L3),
       button("next_screen_layout", RETRO_DEVICE_ID_JOYPAD_R2),
       button("touch_cursor_press", RETRO_DEVICE_ID_JOYPAD_R3),
       {{"touchscreen"}, controls::Part::X, {RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X}},
       {{"touchscreen"}, controls::Part::Y, {RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y}},
       {{"touch"}, controls::Part::Value, {RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED}}});
  std::ranges::move(stick("touch_cursor", RETRO_DEVICE_INDEX_ANALOG_RIGHT), std::back_inserter(encodings));
  return {.devices = {pad("nds.pad", {0}, std::move(encodings))},
          .pinnedOptions = {{"melonds_mic_input", "microphone"},
                            {"melonds_mic_input_active", "always"},
                            {"melonds_show_mic_state", "disabled"}},
          .microphoneControl = platforms::ControlId{"mic"}};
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
      {"mupen64plus_next_libretro", mupen64plusInputProfile},
      {"ppsspp_libretro", ppssppInputProfile},
      {"melondsds_libretro", melonDsDsInputProfile},
  };

  const auto it = PROFILES.find(coreName);
  return it == PROFILES.end() ? std::nullopt : std::optional(it->second());
}

} // namespace firelight::libretro

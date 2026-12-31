#include "controller_pads.hpp"

#include <string>
#include <utility>

namespace firelight::platforms::pads {
namespace {

Control control(std::string id, std::string label, const ControlKind kind) {
  return {ControlId{std::move(id)}, std::move(label), kind};
}

Control button(std::string id, std::string label) {
  return control(std::move(id), std::move(label), ControlKind::Button);
}

Control stick(std::string id, std::string label) {
  return control(std::move(id), std::move(label), ControlKind::Stick);
}

Control pointer(std::string id, std::string label) {
  return control(std::move(id), std::move(label), ControlKind::Pointer);
}

Control relative(std::string id, std::string label) {
  return control(std::move(id), std::move(label), ControlKind::Relative);
}

std::vector<Control> withDpad(std::vector<Control> controls, const std::string &idPrefix = "dpad",
                              const std::string &labelPrefix = "D-Pad") {
  controls.push_back(button(idPrefix + "_up", labelPrefix + " Up"));
  controls.push_back(button(idPrefix + "_down", labelPrefix + " Down"));
  controls.push_back(button(idPrefix + "_left", labelPrefix + " Left"));
  controls.push_back(button(idPrefix + "_right", labelPrefix + " Right"));
  return controls;
}

} // namespace

std::vector<Control> gameBoy() {
  return withDpad({button("a", "A"), button("b", "B"), button("start", "Start"), button("select", "Select")});
}

std::vector<Control> gameBoyAdvance() {
  return withDpad({button("a", "A"), button("b", "B"), button("l", "L"), button("r", "R"), button("start", "Start"),
                   button("select", "Select")});
}

std::vector<Control> nes() {
  return withDpad({button("a", "A"), button("b", "B"), button("start", "Start"), button("select", "Select")});
}

std::vector<Control> nesZapper() { return {pointer("aim", "Aim"), button("trigger", "Trigger")}; }

std::vector<Control> snes() {
  return withDpad({button("a", "A"), button("b", "B"), button("x", "X"), button("y", "Y"), button("l", "L"),
                   button("r", "R"), button("start", "Start"), button("select", "Select")});
}

std::vector<Control> snesMouse() {
  return {relative("motion", "Mouse"), button("left", "Left Button"), button("right", "Right Button")};
}

std::vector<Control> superScope() {
  return {pointer("aim", "Aim"), button("fire", "Fire"), button("cursor", "Cursor"), button("turbo", "Turbo"),
          button("pause", "Pause")};
}

std::vector<Control> nintendo64() {
  auto controls = withDpad({button("a", "A"), button("b", "B"), button("z", "Z"), button("l", "L"), button("r", "R"),
                            button("start", "Start"), button("c_up", "C-Up"), button("c_down", "C-Down"),
                            button("c_left", "C-Left"), button("c_right", "C-Right")});
  controls.push_back(stick("stick", "Control Stick"));
  return controls;
}

std::vector<Control> nintendoDs() {
  auto controls = withDpad({button("a", "A"), button("b", "B"), button("x", "X"), button("y", "Y"), button("l", "L"),
                            button("r", "R"), button("start", "Start"), button("select", "Select"),
                            button("mic", "Microphone"), button("lid", "Close Lid")});
  controls.push_back(pointer("touchscreen", "Touch Screen"));
  controls.push_back(button("touch", "Touch"));
  controls.push_back(stick("touch_cursor", "Touch Cursor"));
  controls.push_back(button("touch_cursor_press", "Touch at Cursor"));
  controls.push_back(button("next_screen_layout", "Next Screen Layout"));
  return controls;
}

std::vector<Control> virtualBoy() {
  const auto leftDpad = withDpad({button("a", "A"), button("b", "B"), button("l", "L"), button("r", "R"),
                                  button("start", "Start"), button("select", "Select")},
                                 "dpad", "Left D-Pad");
  return withDpad(leftDpad, "right_dpad", "Right D-Pad");
}

std::vector<Control> pokemonMini() {
  return withDpad(
      {button("a", "A"), button("b", "B"), button("c", "C"), button("shake", "Shake"), button("power", "Power")});
}

std::vector<Control> sg1000() { return withDpad({button("1", "1"), button("2", "2"), button("pause", "Pause")}); }

std::vector<Control> masterSystem() { return sg1000(); }

std::vector<Control> lightPhaser() { return {pointer("aim", "Aim"), button("trigger", "Trigger")}; }

std::vector<Control> gameGear() { return withDpad({button("1", "1"), button("2", "2"), button("start", "Start")}); }

std::vector<Control> genesis6Button() {
  return withDpad({button("a", "A"), button("b", "B"), button("c", "C"), button("x", "X"), button("y", "Y"),
                   button("z", "Z"), button("mode", "Mode"), button("start", "Start")});
}

std::vector<Control> genesisMouse() {
  return {relative("motion", "Mouse"), button("left", "Left Button"), button("right", "Right Button"),
          button("middle", "Middle Button"), button("start", "Start")};
}

std::vector<Control> menacer() {
  return {pointer("aim", "Aim"), button("trigger", "Trigger"), button("b", "B"), button("c", "C"),
          button("start", "Start")};
}

std::vector<Control> playStationDualShock() {
  auto controls = withDpad({button("cross", "Cross"), button("circle", "Circle"), button("square", "Square"),
                            button("triangle", "Triangle"), button("l1", "L1"), button("r1", "R1"), button("l2", "L2"),
                            button("r2", "R2"), button("l3", "L3"), button("r3", "R3"), button("start", "Start"),
                            button("select", "Select")});
  controls.push_back(stick("left_stick", "Left Stick"));
  controls.push_back(stick("right_stick", "Right Stick"));
  return controls;
}

std::vector<Control> playStationPortable() {
  auto controls = withDpad({button("cross", "Cross"), button("circle", "Circle"), button("square", "Square"),
                            button("triangle", "Triangle"), button("l", "L"), button("r", "R"),
                            button("start", "Start"), button("select", "Select")});
  controls.push_back(stick("stick", "Analog Nub"));
  return controls;
}

std::vector<Control> pcEngine6Button() {
  return withDpad({button("i", "I"), button("ii", "II"), button("iii", "III"), button("iv", "IV"), button("v", "V"),
                   button("vi", "VI"), button("mode", "2/6 Button Switch"), button("run", "Run"),
                   button("select", "Select")});
}

std::vector<Control> wonderSwan() {
  return {button("x1", "X1 (Horizontal), Y2 (Vertical)"),
          button("x2", "X2 (Horizontal), Y3 (Vertical)"),
          button("x3", "X3 (Horizontal), Y4 (Vertical)"),
          button("x4", "X4 (Horizontal), Y1 (Vertical)"),
          button("y1", "Y1 (Horizontal)"),
          button("y2", "Y2 (Horizontal), B (Vertical)"),
          button("y3", "Y3 (Horizontal)"),
          button("y4", "Y4 (Horizontal), A (Vertical)"),
          button("a", "A (Horizontal), X3 (Vertical)"),
          button("b", "B (Horizontal), X4 (Vertical)"),
          button("vertical_x1", "X1 (Vertical)"),
          button("vertical_x2", "X2 (Vertical)"),
          button("start", "Start"),
          button("rotate", "Rotate screen")};
}

std::vector<Control> neoGeoPocket() {
  return withDpad({button("a", "A"), button("b", "B"), button("option", "Option")});
}

} // namespace firelight::platforms::pads

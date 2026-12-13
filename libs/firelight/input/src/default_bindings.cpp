#include <firelight/input/default_bindings.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <map>
#include <string>

namespace firelight::input {
namespace {

using controls::Part;

DefaultBinding button(std::string control, const GamepadInput input) {
  return {BindTarget{platforms::ControlId{std::move(control)}, Part::Value, Sign::Positive}, input};
}

DefaultBinding half(std::string control, const Part part, const Sign sign, const GamepadInput input) {
  return {BindTarget{platforms::ControlId{std::move(control)}, part, sign}, input};
}

void addDpad(std::vector<DefaultBinding> &list, const std::string &prefix, const GamepadInput up,
             const GamepadInput down, const GamepadInput left, const GamepadInput right) {
  list.push_back(button(prefix + "_up", up));
  list.push_back(button(prefix + "_down", down));
  list.push_back(button(prefix + "_left", left));
  list.push_back(button(prefix + "_right", right));
}

std::vector<DefaultBinding> withDpad(std::vector<DefaultBinding> list) {
  addDpad(list, "dpad", DpadUp, DpadDown, DpadLeft, DpadRight);
  return list;
}

void addStick(std::vector<DefaultBinding> &list, const std::string &control, const bool leftStick) {
  list.push_back(half(control, Part::X, Sign::Negative, leftStick ? LeftStickLeft : RightStickLeft));
  list.push_back(half(control, Part::X, Sign::Positive, leftStick ? LeftStickRight : RightStickRight));
  list.push_back(half(control, Part::Y, Sign::Negative, leftStick ? LeftStickUp : RightStickUp));
  list.push_back(half(control, Part::Y, Sign::Positive, leftStick ? LeftStickDown : RightStickDown));
}

std::map<std::string, std::vector<DefaultBinding>> buildTable() {
  std::map<std::string, std::vector<DefaultBinding>> table;

  const auto gameBoy = withDpad({button("a", EastFace), button("b", SouthFace), button("start", Start),
                                 button("select", Select)});
  table["gb.builtin"] = gameBoy;
  table["gbc.builtin"] = gameBoy;
  table["nes.pad"] = gameBoy;

  table["gba.pad"] = withDpad({button("a", EastFace), button("b", SouthFace), button("l", LeftBumper),
                               button("r", RightBumper), button("start", Start), button("select", Select)});

  table["nes.zapper"] = {button("trigger", SouthFace)};

  table["snes.pad"] = withDpad({button("a", EastFace), button("b", SouthFace), button("x", NorthFace),
                                button("y", WestFace), button("l", LeftBumper), button("r", RightBumper),
                                button("start", Start), button("select", Select)});
  table["snes.mouse"] = {button("left", SouthFace), button("right", EastFace)};
  table["snes.super_scope"] = {button("fire", SouthFace), button("cursor", WestFace), button("turbo", NorthFace),
                               button("pause", Start)};

  auto n64 = withDpad({button("a", SouthFace), button("b", WestFace), button("z", LeftTrigger),
                       button("l", LeftBumper), button("r", RightBumper), button("start", Start),
                       button("c_up", RightStickUp), button("c_down", RightStickDown),
                       button("c_left", RightStickLeft), button("c_right", RightStickRight)});
  addStick(n64, "stick", true);
  table["n64.pad"] = n64;

  auto nds = withDpad({button("a", EastFace), button("b", SouthFace), button("x", NorthFace),
                       button("y", WestFace), button("l", LeftBumper), button("r", RightBumper),
                       button("start", Start), button("select", Select), button("mic", LeftTrigger),
                       button("lid", L3), button("touch", R3), button("touch_cursor_press", RightTrigger)});
  addStick(nds, "touch_cursor", false);
  table["nds.pad"] = nds;

  const auto segaEightBit = withDpad({button("1", SouthFace), button("2", EastFace), button("pause", Start)});
  table["sg.pad"] = segaEightBit;
  table["sms.pad"] = segaEightBit;
  table["sms.light_phaser"] = {button("trigger", SouthFace)};
  table["gg.pad"] = withDpad({button("1", SouthFace), button("2", EastFace), button("start", Start)});

  table["md.pad6"] = withDpad({button("a", WestFace), button("b", SouthFace), button("c", EastFace),
                               button("x", LeftBumper), button("y", NorthFace), button("z", RightBumper),
                               button("start", Start), button("mode", Select)});
  table["md.mouse"] = {button("left", SouthFace), button("right", EastFace), button("middle", WestFace),
                       button("start", Start)};
  table["md.menacer"] = {button("trigger", SouthFace), button("b", WestFace), button("c", NorthFace),
                         button("start", Start)};

  auto psp = withDpad({button("cross", SouthFace), button("circle", EastFace), button("square", WestFace),
                       button("triangle", NorthFace), button("l", LeftBumper), button("r", RightBumper),
                       button("start", Start), button("select", Select)});
  addStick(psp, "stick", true);
  table["psp.pad"] = psp;

  auto ps1 = withDpad({button("cross", SouthFace), button("circle", EastFace), button("square", WestFace),
                       button("triangle", NorthFace), button("l1", LeftBumper), button("r1", RightBumper),
                       button("l2", LeftTrigger), button("r2", RightTrigger), button("l3", L3), button("r3", R3),
                       button("start", Start), button("select", Select)});
  addStick(ps1, "left_stick", true);
  addStick(ps1, "right_stick", false);
  table["ps1.dualshock"] = ps1;

  table["pce.pad6"] = withDpad({button("i", EastFace), button("ii", SouthFace), button("iii", WestFace),
                                button("iv", NorthFace), button("v", LeftBumper), button("vi", RightBumper),
                                button("mode", LeftTrigger), button("run", Start), button("select", Select)});

  table["pkmn.pad"] = withDpad({button("a", EastFace), button("b", SouthFace), button("c", RightBumper),
                                button("shake", LeftBumper), button("power", Select)});

  table["ws.pad"] = {button("x1", DpadUp),           button("x2", DpadRight),          button("x3", DpadDown),
                     button("x4", DpadLeft),         button("y1", RightTrigger),       button("y2", RightBumper),
                     button("y3", LeftTrigger),      button("y4", LeftBumper),         button("a", EastFace),
                     button("b", SouthFace),         button("vertical_x1", WestFace),  button("vertical_x2", NorthFace),
                     button("start", Start),         button("rotate", Select)};

  table["ngp.pad"] = withDpad({button("a", SouthFace), button("b", EastFace), button("option", Start)});

  auto virtualBoy = withDpad({button("a", EastFace), button("b", SouthFace), button("l", LeftBumper),
                              button("r", RightBumper), button("start", Start), button("select", Select)});
  addDpad(virtualBoy, "right_dpad", RightStickUp, RightStickDown, RightStickLeft, RightStickRight);
  table["vb.pad"] = virtualBoy;

  return table;
}

enum MouseButton { LeftClick, RightClick, MiddleClick };

const std::map<std::string, std::vector<std::pair<std::string, MouseButton>>> &mouseButtonDefaults() {
  static const std::map<std::string, std::vector<std::pair<std::string, MouseButton>>> TABLE = {
      {"nes.zapper", {{"trigger", LeftClick}}},
      {"snes.super_scope", {{"fire", LeftClick}}},
      {"sms.light_phaser", {{"trigger", LeftClick}}},
      {"md.menacer", {{"trigger", LeftClick}}},
      {"nds.pad", {{"touch", LeftClick}}},
      {"snes.mouse", {{"left", LeftClick}, {"right", RightClick}}},
      {"md.mouse", {{"left", LeftClick}, {"right", RightClick}, {"middle", MiddleClick}}},
  };
  return TABLE;
}

void addMouseDefaults(BindingSet &set, const platforms::ControllerTypeId &type) {
  if (const auto controllerType = platforms::findControllerType(type)) {
    for (const auto &control : controllerType->controls) {
      if (control.kind == platforms::ControlKind::Pointer) {
        set[BindTarget{control.id}].push_back(Binding{.source = {.type = SourceType::Pointer}});
      } else if (control.kind == platforms::ControlKind::Relative) {
        set[BindTarget{control.id}].push_back(Binding{.source = {.type = SourceType::MouseMotion}});
      }
    }
  }

  if (const auto it = mouseButtonDefaults().find(type.value); it != mouseButtonDefaults().end()) {
    for (const auto &[control, button] : it->second) {
      set[BindTarget{platforms::ControlId{control}}].push_back(
          Binding{.source = {.type = SourceType::MouseButton, .code = button}});
    }
  }
}

} // namespace

const std::vector<DefaultBinding> &defaultPadBindings(const platforms::ControllerTypeId &type) {
  static const auto TABLE = buildTable();
  static constexpr std::vector<DefaultBinding> NONE;

  const auto it = TABLE.find(type.value);
  return it == TABLE.end() ? NONE : it->second;
}

const std::map<GamepadInput, Key> &defaultKeys() {
  static const std::map<GamepadInput, Key> KEYS = {
      {DpadUp, Key::Up},
      {DpadDown, Key::Down},
      {DpadLeft, Key::Left},
      {DpadRight, Key::Right},
      {LeftStickUp, Key::I},
      {LeftStickDown, Key::K},
      {LeftStickLeft, Key::J},
      {LeftStickRight, Key::L},
      {RightStickUp, Key::T},
      {RightStickDown, Key::G},
      {RightStickLeft, Key::F},
      {RightStickRight, Key::H},
      {L3, Key::M},
      {R3, Key::B},
      {WestFace, Key::A},
      {SouthFace, Key::Z},
      {EastFace, Key::X},
      {NorthFace, Key::S},
      {LeftBumper, Key::Q},
      {RightBumper, Key::W},
      {LeftTrigger, Key::E},
      {RightTrigger, Key::R},
      {Start, Key::Return},
      {Select, Key::LeftShift},
  };
  return KEYS;
}

std::optional<Key> defaultKey(const GamepadInput input) {
  const auto &keys = defaultKeys();
  const auto it = keys.find(input);
  return it == keys.end() ? std::nullopt : std::optional(it->second);
}

BindingSet defaultBindings(const platforms::ControllerTypeId &type, const DeviceType device) {
  BindingSet set;
  for (const auto &[target, input] : defaultPadBindings(type)) {
    Binding binding;
    if (device == DeviceType::Keyboard) {
      const auto key = defaultKey(input);
      if (!key) {
        continue;
      }
      binding.source = {.type = SourceType::Key, .code = static_cast<int>(*key)};
    } else {
      binding.source = {.type = SourceType::Button, .code = input};
    }

    set[target].push_back(binding);
  }

  addMouseDefaults(set, type);
  return set;
}

} // namespace firelight::input

#pragma once
#include <firelight/input/gamepad_input.hpp>

#include <nlohmann/json.hpp>
#include <vector>

namespace firelight::input {

enum class SourceType {
  None,
  Button,      // a GamepadInput
  Key,         // a Key
  Pointer,     // where the mouse is over the game image
  MouseMotion, // how far the mouse moved since the last poll
  MouseButton, // 0 left, 1 right, 2 middle
};

NLOHMANN_JSON_SERIALIZE_ENUM(SourceType, {
                                             {SourceType::None, "none"},
                                             {SourceType::Button, "button"},
                                             {SourceType::Key, "key"},
                                             {SourceType::Pointer, "pointer"},
                                             {SourceType::MouseMotion, "mouse_motion"},
                                             {SourceType::MouseButton, "mouse_button"},
                                         })

struct InputSource {
  SourceType type = SourceType::None;
  int code = 0; // GamepadInput or Key
  std::vector<int> modifiers;

  bool operator==(const InputSource &other) const {
    return type == other.type && code == other.code && modifiers == other.modifiers;
  }
};

inline void to_json(nlohmann::json &j, const InputSource &s) {
  j = nlohmann::json{{"type", s.type}, {"code", s.code}};
  if (!s.modifiers.empty()) {
    j["modifiers"] = s.modifiers;
  }
}

inline void from_json(const nlohmann::json &j, InputSource &s) {
  j.at("type").get_to(s.type);
  j.at("code").get_to(s.code);
  if (j.contains("modifiers")) {
    j.at("modifiers").get_to(s.modifiers);
  } else {
    s.modifiers.clear();
  }
}

} // namespace firelight::input

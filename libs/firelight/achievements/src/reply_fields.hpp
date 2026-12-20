#pragma once

#include <cstdint>
#include <nlohmann/json.hpp>
#include <string>

namespace firelight::achievements {

inline bool flagIn(const nlohmann::json &body, const char *key) {
  const auto it = body.find(key);
  return it != body.end() && it->is_boolean() && it->get<bool>();
}

inline std::string textIn(const nlohmann::json &body, const char *key) {
  const auto it = body.find(key);
  return it != body.end() && it->is_string() ? it->get<std::string>() : std::string{};
}

inline int64_t numberIn(const nlohmann::json &body, const char *key) {
  const auto it = body.find(key);
  return it != body.end() && it->is_number_integer() ? it->get<int64_t>() : 0;
}

inline const nlohmann::json &listIn(const nlohmann::json &body, const char *key) {
  static const nlohmann::json EMPTY = nlohmann::json::array();
  const auto it = body.find(key);
  return it != body.end() && it->is_array() ? *it : EMPTY;
}

} // namespace firelight::achievements

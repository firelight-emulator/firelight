#pragma once

#include <charconv>
#include <cstdint>
#include <optional>
#include <sstream>
#include <string>
#include <unordered_map>

namespace firelight::achievements {

inline std::unordered_map<std::string, std::string> parseQueryParams(const std::string &query) {
  std::unordered_map<std::string, std::string> params;
  std::istringstream stream(query);
  std::string param;

  while (std::getline(stream, param, '&')) {
    if (const std::size_t pos = param.find('='); pos != std::string::npos) {
      params[param.substr(0, pos)] = param.substr(pos + 1);
    }
  }

  return params;
}

inline std::string paramOf(const std::unordered_map<std::string, std::string> &params, const std::string &key) {
  const auto it = params.find(key);
  return it == params.end() ? std::string{} : it->second;
}

inline std::optional<uint32_t> parseId(const std::string &text) {
  uint32_t id = 0;
  const auto [end, error] = std::from_chars(text.data(), text.data() + text.size(), id);
  if (error != std::errc{} || end != text.data() + text.size() || id == 0) {
    return std::nullopt;
  }
  return id;
}

} // namespace firelight::achievements

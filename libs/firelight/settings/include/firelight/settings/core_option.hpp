#pragma once

#include <string>
#include <vector>

namespace firelight::settings {

/// One selectable value of a core option
struct CoreOptionValue {
  std::string value;
  std::string label;
};

/// A libretro core option from the core
struct CoreOption {
  std::string key;
  std::string label;
  std::string description;
  std::string defaultValue;
  std::vector<CoreOptionValue> values;
  std::string category; // empty is uncategorized/top level
  std::string categoryLabel;
};

} // namespace firelight::settings

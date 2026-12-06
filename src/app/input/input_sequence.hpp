#pragma once
#include <vector>

namespace firelight::input {

struct InputSequence {
  std::vector<int> modifiers;
  int input;
};

} // namespace firelight::input
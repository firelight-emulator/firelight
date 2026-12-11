#include <firelight/input/igamepad.hpp>

#include <firelight/input/gamepad_profile.hpp>

namespace firelight::input {

int IGamepad::getProfileId() const {
  const auto profile = getProfile();
  return profile ? profile->getId() : -1;
}

} // namespace firelight::input

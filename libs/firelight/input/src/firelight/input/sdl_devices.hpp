#pragma once

#include <firelight/input/gamepad_input.hpp>

#include <atomic>
#include <cstdint>
#include <string>
#include <utility>
#include <vector>

namespace firelight::input {

class InputServiceImpl;

class SdlDevices {
public:
  SdlDevices(InputServiceImpl &service, const std::string &mappingsPath);
  ~SdlDevices();

  SdlDevices(const SdlDevices &) = delete;
  SdlDevices &operator=(const SdlDevices &) = delete;

  void run();
  void stop();

  static std::vector<std::pair<GamepadInput, int16_t>> sdlAxisToInputs(int sdlAxis, int value);

private:
  void openSdlGamepad(int deviceIndex);

  InputServiceImpl &m_service;
  std::atomic<bool> m_running{true};
};

} // namespace firelight::input

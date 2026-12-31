#include <firelight/input/sdl_devices.hpp>

#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sdl_controller.hpp>

#include <SDL.h>
#include <SDL_hints.h>
#include <algorithm>
#include <spdlog/spdlog.h>

namespace firelight::input {

namespace {
const std::map<int, GamepadInput> sdlToGamepadInputs = {{SDL_CONTROLLER_BUTTON_A, SouthFace},
                                                        {SDL_CONTROLLER_BUTTON_B, EastFace},
                                                        {SDL_CONTROLLER_BUTTON_X, WestFace},
                                                        {SDL_CONTROLLER_BUTTON_Y, NorthFace},
                                                        {SDL_CONTROLLER_BUTTON_DPAD_UP, DpadUp},
                                                        {SDL_CONTROLLER_BUTTON_DPAD_DOWN, DpadDown},
                                                        {SDL_CONTROLLER_BUTTON_DPAD_LEFT, DpadLeft},
                                                        {SDL_CONTROLLER_BUTTON_DPAD_RIGHT, DpadRight},
                                                        {SDL_CONTROLLER_BUTTON_START, Start},
                                                        {SDL_CONTROLLER_BUTTON_BACK, Select},
                                                        {SDL_CONTROLLER_BUTTON_LEFTSHOULDER, LeftBumper},
                                                        {SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, RightBumper},
                                                        {SDL_CONTROLLER_BUTTON_LEFTSTICK, L3},
                                                        {SDL_CONTROLLER_BUTTON_RIGHTSTICK, R3},
                                                        {SDL_CONTROLLER_BUTTON_GUIDE, Home}};

constexpr int SDL_SERVICES = SDL_INIT_GAMECONTROLLER | SDL_INIT_HAPTIC;
} // namespace

SdlDevices::SdlDevices(InputServiceImpl &service, const std::string &mappingsPath) : m_service(service) {
  SDL_SetHint(SDL_HINT_APP_NAME, "Firelight");
  SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");

  if (SDL_Init(SDL_SERVICES) < 0) {
    spdlog::error("SDL could not initialize! SDL_Error: {}", SDL_GetError());
  }

  if (SDL_GameControllerAddMappingsFromFile(mappingsPath.c_str()) < 0) {
    spdlog::warn("Could not load the controller mappings from {}: {}", mappingsPath, SDL_GetError());
  }
}

SdlDevices::~SdlDevices() {
  if (m_running) {
    stop();
  }
}

std::vector<std::pair<GamepadInput, int16_t>> SdlDevices::sdlAxisToInputs(const int sdlAxis, const int value) {
  const auto magnitude = [](const int v) { return static_cast<int16_t>(std::min(std::abs(v), 32767)); };
  const int16_t neg = value < 0 ? magnitude(value) : 0;
  const int16_t pos = value > 0 ? magnitude(value) : 0;

  switch (sdlAxis) {
  case SDL_CONTROLLER_AXIS_LEFTX:
    return {{LeftStickLeft, neg}, {LeftStickRight, pos}};
  case SDL_CONTROLLER_AXIS_LEFTY:
    return {{LeftStickUp, neg}, {LeftStickDown, pos}};
  case SDL_CONTROLLER_AXIS_RIGHTX:
    return {{RightStickLeft, neg}, {RightStickRight, pos}};
  case SDL_CONTROLLER_AXIS_RIGHTY:
    return {{RightStickUp, neg}, {RightStickDown, pos}};
  case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
    return {{LeftTrigger, pos}};
  case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
    return {{RightTrigger, pos}};
  default:
    return {};
  }
}

void SdlDevices::run() {
  spdlog::info("Starting SDL devices...");
  while (m_running) {
    SDL_Event ev;
    while (SDL_WaitEvent(&ev)) {
      switch (ev.type) {
      case SDL_CONTROLLERDEVICEADDED:
        openSdlGamepad(ev.cdevice.which);
        break;
      case SDL_CONTROLLERDEVICEREMOVED:
        m_service.removeGamepadByInstanceId(ev.cdevice.which);
        break;
      case SDL_CONTROLLERAXISMOTION:
        for (const auto &[input, value] : sdlAxisToInputs(ev.caxis.axis, ev.caxis.value)) {
          m_service.setInput(ev.caxis.which, input, value);
        }
        break;
      case SDL_CONTROLLERBUTTONUP:
      case SDL_CONTROLLERBUTTONDOWN: {
        const auto input = sdlToGamepadInputs.find(ev.cbutton.button);
        if (input != sdlToGamepadInputs.end()) {
          m_service.setInput(ev.cbutton.which, input->second, ev.type == SDL_CONTROLLERBUTTONDOWN ? 32767 : 0);
        }
        break;
      }
      case SDL_KEYDOWN:
      case SDL_KEYUP:
      case SDL_JOYAXISMOTION:
      case SDL_JOYBUTTONUP:
      case SDL_JOYBUTTONDOWN:
      case SDL_JOYDEVICEADDED:
      case SDL_JOYDEVICEREMOVED:
        spdlog::debug("Ignoring event type: {}", ev.type);
        break;
      case SDL_QUIT:
        spdlog::info("Quitting SDL devices");
        SDL_QuitSubSystem(SDL_SERVICES);
        SDL_Quit();
        return;
      default:
        spdlog::debug("Got an unhandled SDL event {}", ev.type);
        break;
      }
    }
  }

  SDL_QuitSubSystem(SDL_SERVICES);
  SDL_Quit();

  spdlog::info("Stopping SDL devices...");
}

void SdlDevices::stop() {
  m_running = false;
  SDL_Event quitEvent;
  quitEvent.type = SDL_QUIT;
  SDL_PushEvent(&quitEvent);
}

void SdlDevices::openSdlGamepad(const int deviceIndex) {
  const auto gameController = SDL_GameControllerOpen(deviceIndex);

  if (!gameController) {
    spdlog::error("Failed to open game controller: {}", SDL_GetError());
    return;
  }

  const auto joystick = SDL_GameControllerGetJoystick(gameController);
  auto joystickInstanceId = SDL_JoystickInstanceID(joystick);

  if (m_service.hasGamepad(joystickInstanceId)) {
    spdlog::debug("Gamepad already exists: {}", joystickInstanceId);
    return;
  }

  m_service.addGamepad(std::make_shared<SdlController>(gameController));
}

} // namespace firelight::input

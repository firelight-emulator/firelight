// TODO: NEEDS REVIEW
#include "firelight/event_dispatcher.hpp"

#include <firelight/input/sdl_input_service.hpp>

#include <SDL_hints.h>
#include <algorithm>
#include <spdlog/spdlog.h>

namespace firelight::input {

// Axis magnitude past which a stick counts as a directional press for menu
// navigation (25% of the int16 range)
constexpr int NAV_STICK_THRESHOLD = 8192;

SDLInputService::SDLInputService(const controls::LayoutRegistry &layouts, const controls::IPortSetupSource &portSetupSource, IControllerRepository &gamepadRepository) : m_layouts(layouts), m_portSetupSource(portSetupSource), m_gamepadRepository(gamepadRepository) {
  SDL_SetHint(SDL_HINT_APP_NAME, "Firelight");
  SDL_SetHint(SDL_HINT_GAMECONTROLLER_USE_BUTTON_LABELS, "0");

  if (SDL_Init(m_sdlServices) < 0) {
    spdlog::error("SDL could not initialize! SDL_Error: {}", SDL_GetError());
  }

  SDL_GameControllerAddMappingsFromFile("gamecontrollerdb.txt");

  // Feed keyboard key events into the shortcut engine (the keyboard is treated
  // like any other device)
  m_keyboardKeyConnection =
      EventDispatcher::instance().subscribe<KeyboardKeyEvent>([this](const KeyboardKeyEvent &event) {
        // Snapshot the keyboard under the device lock, then feed the engine
        // without holding it (the engine takes its own lock)
        std::shared_ptr<IGamepad> keyboard;
        {
          std::shared_lock lock(m_devicesMutex);
          keyboard = m_keyboard;
        }
        if (keyboard) {
          m_shortcutEngine.onInput(keyboard->getPlayerIndex(), keyboard.get(), event.key, event.pressed);
        }
      });
}

void SDLInputService::setHotkeysEnabled(const bool enabled, const std::optional<DeviceType> only) {
  // Snapshot under the lock, then talk to the engine without it: the engine
  // takes its own, and the device collections are read by other threads
  std::vector<std::shared_ptr<IGamepad>> devices;
  {
    std::shared_lock lock(m_devicesMutex);
    devices.assign(m_gamepads.begin(), m_gamepads.end());
    if (m_keyboard) {
      devices.push_back(m_keyboard);
    }
  }
  for (const auto &device : devices) {
    if (!only || device->getDeviceType() == *only) {
      m_shortcutEngine.setHotkeysEnabled(device.get(), enabled);
    }
  }
}

void SDLInputService::setShortcutContext(const int scope) { m_shortcutEngine.setContext(scope); }

void SDLInputService::setRumbleScale(const int profileId, const int percent) {
  forEachGamepadUsingProfile(profileId, [percent](IGamepad &gamepad) { gamepad.setRumbleScale(percent); });
}

void SDLInputService::setLightColor(const int profileId, const std::optional<uint32_t> rgb) {
  forEachGamepadUsingProfile(profileId, [rgb](IGamepad &gamepad) { gamepad.setLightColor(rgb); });
}

std::string SDLInputService::getProfileName(const int profileId) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile ? profile->getName() : std::string{};
}

bool SDLInputService::renameProfile(const int profileId, std::string name) {
  return m_gamepadRepository.renameProfile(profileId, std::move(name));
}

bool SDLInputService::isKeyboardProfile(const int profileId) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile && profile->isKeyboardProfile();
}

std::shared_ptr<InputMapping> SDLInputService::findMapping(const int profileId, const int platformId,
                                                           const int controllerType) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile ? profile->getMappingForPlatformAndController(platformId, controllerType) : nullptr;
}

std::optional<int> SDLInputService::getMappedInput(const int profileId, const int platformId, const int controllerType,
                                                   const GamepadInput input) {
  const auto mapping = findMapping(profileId, platformId, controllerType);
  return mapping ? mapping->getMappedInput(input) : std::nullopt;
}

void SDLInputService::setMappedInput(const int profileId, const int platformId, const int controllerType,
                                     const GamepadInput input, const int mappedInput) {
  if (const auto mapping = findMapping(profileId, platformId, controllerType)) {
    mapping->addMapping(input, mappedInput);
    mapping->sync();
  }
}

void SDLInputService::removeMappedInput(const int profileId, const int platformId, const int controllerType,
                                        const GamepadInput input) {
  if (const auto mapping = findMapping(profileId, platformId, controllerType)) {
    mapping->removeMapping(input);
    mapping->sync();
  }
}

void SDLInputService::forEachGamepadUsingProfile(const int profileId, const std::function<void(IGamepad &)> &apply) {
  std::shared_lock lock(m_devicesMutex);
  for (const auto &gamepad : m_gamepads) {
    if (!gamepad) {
      continue;
    }

    const auto profile = gamepad->getProfile();
    if (profile && profile->getId() == profileId) {
      apply(*gamepad);
    }
  }
}

SDLInputService::~SDLInputService() {
  if (m_running) {
    stop();
  }
}

std::shared_ptr<GamepadProfile> SDLInputService::resolveProfileForGamepad(const std::shared_ptr<IGamepad> &gamepad) {
  std::shared_ptr<GamepadProfile> profile;

  // A per-game override (if active) wins over the device's stored default
  if (m_gameProfileOverride.has_value()) {
    profile = m_gamepadRepository.getProfile(*m_gameProfileOverride);
  }

  if (!profile) {
    const auto info = m_gamepadRepository.getDeviceInfo(gamepad->getDeviceIdentifier());
    if (info) {
      profile = m_gamepadRepository.getProfile(info->profileId);
    } else {
      const auto name = "Default " + gamepad->getName() + " Profile";
      profile = m_gamepadRepository.createProfile(name, gamepad->getDeviceType());
      m_gamepadRepository.updateDeviceInfo(gamepad->getDeviceIdentifier(),
                                           DeviceInfo{gamepad->getName(), profile->getId()});
    }
  }

  // Flag keyboard profiles for the UI (key labels vs button labels). Derived
  // from the device type, so the keyboard is not a separate code path
  if (profile && gamepad->getDeviceType() == DeviceType::Keyboard) {
    profile->setIsKeyboardProfile(true);
  }
  return profile;
}

void SDLInputService::publishConnected(const std::shared_ptr<IGamepad> &gamepad) {
  EventDispatcher::instance().publish(GamepadConnectedEvent{gamepad});
}

void SDLInputService::publishDisconnected(const int playerIndex) {
  EventDispatcher::instance().publish(GamepadDisconnectedEvent{playerIndex});
}

void SDLInputService::assignToSlot(const int slot, const std::shared_ptr<IGamepad> &gamepad) {
  m_playerSlots[slot] = gamepad;
  gamepad->setPlayerIndex(slot);
  spdlog::info("Assigned {} to player number {}", gamepad->getName(), slot + 1);
}

void SDLInputService::assignPlayerSlot(const std::shared_ptr<IGamepad> &gamepad) {
  const int nextSlot = getNextAvailablePlayerIndex();

  // When gamepads are preferred, a new gamepad bumps the keyboard out of the
  // earliest slot it occupies
  if (gamepad->getDeviceType() == DeviceType::Gamepad && m_preferGamepadOverKeyboard && m_keyboard) {
    for (int i = 0; i < MAX_PLAYERS; ++i) {
      const auto it = m_playerSlots.find(i);
      if (it == m_playerSlots.end() || it->second == nullptr) {
        assignToSlot(i, gamepad);
        return;
      }
      if (it->second == m_keyboard) {
        if (nextSlot != -1) {
          moveGamepadToPlayerIndex(i, nextSlot);
        }
        assignToSlot(i, gamepad);
        return;
      }
    }
    gamepad->setPlayerIndex(-1);
    return;
  }

  if (nextSlot != -1) {
    assignToSlot(nextSlot, gamepad);
  } else {
    gamepad->setPlayerIndex(-1);
  }
}

int SDLInputService::addGamepad(std::shared_ptr<IGamepad> gamepad) {
  {
    std::unique_lock lock(m_devicesMutex);
    gamepad->setProfile(resolveProfileForGamepad(gamepad));
    m_gamepads.emplace_back(gamepad);
    assignPlayerSlot(gamepad);
  }
  publishConnected(gamepad); // outside the lock: subscribers read slots
  return gamepad->getPlayerIndex();
}

void SDLInputService::reapplyDeviceProfiles() {
  for (const auto &gamepad : m_gamepads) {
    if (gamepad) {
      gamepad->setProfile(resolveProfileForGamepad(gamepad));
    }
  }
}

bool SDLInputService::promoteDeviceToPlayerOne(const std::shared_ptr<IGamepad> &gamepad) {
  // Precondition: m_devicesMutex is held by the caller
  const int current = gamepad->getPlayerIndex();
  if (current == 0) {
    return false; // already player one
  }

  const auto slotIt = m_playerSlots.find(0);
  const auto occupant = slotIt != m_playerSlots.end() ? slotIt->second : nullptr;
  assignToSlot(0, gamepad);

  // Move whoever held player one into the promoted device's old slot
  if (current >= 0) {
    if (occupant) {
      assignToSlot(current, occupant);
    } else {
      m_playerSlots.erase(current);
    }
  } else if (occupant) {
    // The promoted device had no slot; give the old occupant the next free one
    const int free = getNextAvailablePlayerIndex();
    if (free != -1) {
      assignToSlot(free, occupant);
    } else {
      occupant->setPlayerIndex(-1);
    }
  }

  return true; // caller publishes GamepadOrderChangedEvent outside the lock
}

void SDLInputService::applyGameContext(std::optional<std::string> contentHash, const int platformId) {
  bool orderChanged = false;
  {
    std::unique_lock lock(m_devicesMutex);
    // 1. Per-game profile override
    m_gameProfileOverride =
        contentHash.has_value() ? m_gamepadRepository.getGameProfileOverride(*contentHash) : std::nullopt;
    reapplyDeviceProfiles();

    // 2. Preferred controller type for this platform: if a connected controller
    //    matches, promote it to player one. A CLI `--controller` session
    //    override for this platform wins over the stored preference
    if (platformId >= 0) {
      const auto sessionIt = m_sessionPreferredTypes.find(platformId);
      const std::optional<int> preferred = sessionIt != m_sessionPreferredTypes.end()
                                               ? std::optional<int>(sessionIt->second)
                                               : m_gamepadRepository.getPlatformPreferredType(platformId);
      if (preferred.has_value()) {
        for (const auto &gamepad : m_gamepads) {
          if (gamepad && static_cast<int>(gamepad->getType()) == *preferred) {
            orderChanged = promoteDeviceToPlayerOne(gamepad);
            break;
          }
        }
      }
    }
  }
  if (orderChanged) {
    EventDispatcher::instance().publish(GamepadOrderChangedEvent{});
  }
}

void SDLInputService::clearGameContext() {
  std::unique_lock lock(m_devicesMutex);
  m_gameProfileOverride = std::nullopt;
  reapplyDeviceProfiles();
}

void SDLInputService::setSessionPreferredControllerType(const int platformId, const int gamepadType) {
  std::unique_lock lock(m_devicesMutex);
  if (gamepadType < 0) {
    m_sessionPreferredTypes.erase(platformId);
  } else {
    m_sessionPreferredTypes[platformId] = gamepadType;
  }
}

bool SDLInputService::removeGamepadByInstanceId(int instanceId) {
  std::shared_ptr<IGamepad> removed;
  int removedSlot = -1;
  {
    std::unique_lock lock(m_devicesMutex);
    for (auto it = m_gamepads.begin(); it != m_gamepads.end(); ++it) {
      if (!*it || (*it)->getInstanceId() != instanceId) {
        continue;
      }
      removed = *it;
      removedSlot = removed->getPlayerIndex();

      for (int i = 0; i < MAX_PLAYERS; ++i) {
        if (m_playerSlots.contains(i) && m_playerSlots[i] == removed) {
          m_playerSlots.erase(i);
        }
      }

      removed->setPlayerIndex(-1);
      removed->disconnect();
      m_gamepads.erase(it);
      break;
    }
  }

  if (removed) {
    spdlog::info("Removing gamepad: {}", instanceId);
    // Both take their own locks; do them outside m_devicesMutex
    m_shortcutEngine.forgetDevice(removed.get());
    // Held inputs are keyed by slot, so leaving them behind would make the next
    // device in this slot look like it was already holding them
    m_gamepadLastStates.erase(removedSlot);
    publishDisconnected(removedSlot);
  }
  return true;
}

bool SDLInputService::removeGamepadByPlayerIndex(int playerIndex) {
  const auto gamepad = getPlayerGamepad(playerIndex);
  if (!gamepad) {
    return true;
  }
  return removeGamepadByInstanceId(gamepad->getInstanceId());
}

std::vector<std::shared_ptr<IGamepad>> SDLInputService::listGamepads() {
  std::shared_lock lock(m_devicesMutex);
  std::vector<std::shared_ptr<IGamepad>> connectedGamepads(m_gamepads.begin(), m_gamepads.end());
  if (m_keyboard) {
    connectedGamepads.emplace_back(m_keyboard);
  }

  return connectedGamepads;
}

std::shared_ptr<IGamepad> SDLInputService::getPlayerGamepad(const int playerIndex) {
  std::shared_lock lock(m_devicesMutex);
  const auto it = m_playerSlots.find(playerIndex);
  return it != m_playerSlots.end() ? it->second : nullptr;
}

std::shared_ptr<IGamepad> SDLInputService::findGamepadByInstanceId(const int instanceId) {
  std::shared_lock lock(m_devicesMutex);
  for (const auto &gamepad : m_gamepads) {
    if (gamepad && gamepad->getInstanceId() == instanceId) {
      return gamepad;
    }
  }
  return nullptr;
}

std::shared_ptr<libretro::IRetroPad> SDLInputService::getRetropadForPlayerIndex(const int t_player) {
  return getPlayerGamepad(t_player);
}

std::pair<int16_t, int16_t> SDLInputService::getPointerPosition() const { return {m_mouseX.load(), m_mouseY.load()}; }

bool SDLInputService::isPressed() const { return m_mousePressed; }

void SDLInputService::updateMouseState(double x, double y, bool mousePressed) {
  m_mouseX.store(static_cast<int16_t>(x * 32767));
  m_mouseY.store(static_cast<int16_t>(y * 32767));
  m_mousePressed = mousePressed;
}

void SDLInputService::nudgeCursor(const int dx, const int dy) {
  if (dx == 0 && dy == 0) {
    return;
  }
  m_mouseX.store(static_cast<int16_t>(std::clamp(m_mouseX.load() + dx, -32767, 32767)));
  m_mouseY.store(static_cast<int16_t>(std::clamp(m_mouseY.load() + dy, -32767, 32767)));
  // A gamepad is actively aiming, so the "gun" is on-screen; clear any stale
  // off-screen flag left by the mouse leaving the game surface
  m_mouseOffscreen.store(false);
  // Feed relative motion too so RETRO_DEVICE_MOUSE devices react to the stick
  m_mouseRelX.fetch_add(dx);
  m_mouseRelY.fetch_add(dy);
}

void SDLInputService::updateMousePressed(bool mousePressed) { m_mousePressed = mousePressed; }

std::pair<int16_t, int16_t> SDLInputService::getRelativeMotion() {
  const int dx = m_mouseRelX.exchange(0);
  const int dy = m_mouseRelY.exchange(0);
  return {static_cast<int16_t>(std::clamp(dx, -32768, 32767)), static_cast<int16_t>(std::clamp(dy, -32768, 32767))};
}

bool SDLInputService::isMouseButtonPressed(const int retroMouseButtonId) const {
  switch (retroMouseButtonId) {
  case RETRO_DEVICE_ID_MOUSE_LEFT:
    return m_mousePressed;
  case RETRO_DEVICE_ID_MOUSE_RIGHT:
    return m_mouseRightPressed.load();
  case RETRO_DEVICE_ID_MOUSE_MIDDLE:
    return m_mouseMiddlePressed.load();
  default:
    return false;
  }
}

bool SDLInputService::isPointerOffscreen() const { return m_mouseOffscreen.load(); }

void SDLInputService::updateMouseButtons(const bool left, const bool right, const bool middle) {
  m_mousePressed = left;
  m_mouseRightPressed.store(right);
  m_mouseMiddlePressed.store(middle);
}

void SDLInputService::updateMouseMotion(const int dx, const int dy) {
  m_mouseRelX.fetch_add(dx);
  m_mouseRelY.fetch_add(dy);
}

void SDLInputService::updateMouseOffscreen(const bool offscreen) { m_mouseOffscreen.store(offscreen); }

std::vector<std::pair<GamepadInput, bool>> SDLInputService::decodeAxisMotion(const int sdlAxis, const int value) {
  switch (sdlAxis) {
  case SDL_CONTROLLER_AXIS_LEFTX:
    return {{LeftStickLeft, value < -NAV_STICK_THRESHOLD}, {LeftStickRight, value > NAV_STICK_THRESHOLD}};
  case SDL_CONTROLLER_AXIS_LEFTY:
    return {{LeftStickUp, value < -NAV_STICK_THRESHOLD}, {LeftStickDown, value > NAV_STICK_THRESHOLD}};
  case SDL_CONTROLLER_AXIS_RIGHTX:
    return {{RightStickLeft, value < -NAV_STICK_THRESHOLD}, {RightStickRight, value > NAV_STICK_THRESHOLD}};
  case SDL_CONTROLLER_AXIS_RIGHTY:
    return {{RightStickUp, value < -NAV_STICK_THRESHOLD}, {RightStickDown, value > NAV_STICK_THRESHOLD}};
  // Triggers rest at zero and only travel positive, so there is no opposite
  // direction to clear
  case SDL_CONTROLLER_AXIS_TRIGGERLEFT:
    return {{LeftTrigger, value >= NAV_STICK_THRESHOLD}};
  case SDL_CONTROLLER_AXIS_TRIGGERRIGHT:
    return {{RightTrigger, value >= NAV_STICK_THRESHOLD}};
  default:
    return {};
  }
}

void SDLInputService::handleAxisMotion(const int instanceId, const int sdlAxis, const int value) {
  const auto magnitude = [](const int v) { return static_cast<int16_t>(std::min(std::abs(v), 32767)); };
  const int16_t neg = value < 0 ? magnitude(value) : 0;
  const int16_t pos = value > 0 ? magnitude(value) : 0;

  switch (sdlAxis) {
  case SDL_CONTROLLER_AXIS_LEFTX:  setInputState(instanceId, LeftStickLeft, neg);  setInputState(instanceId, LeftStickRight, pos); break;
  case SDL_CONTROLLER_AXIS_LEFTY:  setInputState(instanceId, LeftStickUp, neg);    setInputState(instanceId, LeftStickDown, pos);  break;
  case SDL_CONTROLLER_AXIS_RIGHTX: setInputState(instanceId, RightStickLeft, neg); setInputState(instanceId, RightStickRight, pos); break;
  case SDL_CONTROLLER_AXIS_RIGHTY: setInputState(instanceId, RightStickUp, neg);   setInputState(instanceId, RightStickDown, pos); break;
  case SDL_CONTROLLER_AXIS_TRIGGERLEFT:  setInputState(instanceId, LeftTrigger, pos);  break;
  case SDL_CONTROLLER_AXIS_TRIGGERRIGHT: setInputState(instanceId, RightTrigger, pos); break;
  default: return;
  }

  const auto gamepad = findGamepadByInstanceId(instanceId);
  if (!gamepad) {
    return;
  }

  const auto index = gamepad->getPlayerIndex();
  for (const auto &[input, pressed] : decodeAxisMotion(sdlAxis, value)) {
    setGamepadInputState(index, gamepad.get(), input, pressed);
  }
}

void SDLInputService::setGamepadInputState(const int playerIndex, IGamepad *gamepad, const GamepadInput input,
                                           const bool pressed) {
  {
    std::unique_lock lock(m_devicesMutex);
    if (m_gamepadLastStates[playerIndex][input] == pressed) {
      return;
    }

    m_gamepadLastStates[playerIndex][input] = pressed;
  }

  m_shortcutEngine.onInput(playerIndex, gamepad, input, pressed);

  EventDispatcher::instance().publish(GamepadInputEvent{
      .gamepad = gamepad,
      .playerIndex = playerIndex,
      .input = input,
      .pressed = pressed,
  });
}

void SDLInputService::run() {
  spdlog::info("Starting SDL Input Service...");
  while (m_running) {
    SDL_Event ev;
    while (SDL_WaitEvent(&ev)) {
      switch (ev.type) {
      case SDL_CONTROLLERDEVICEADDED:
        openSdlGamepad(ev.cdevice.which);
        break;
      case SDL_CONTROLLERDEVICEREMOVED: {
        {
          std::lock_guard lock(m_deviceStateMutex);
          m_deviceStates.erase(ev.cdevice.which);
        }
        removeGamepadByInstanceId(ev.cdevice.which);
        break;
      }
      case SDL_CONTROLLERAXISMOTION:
        handleAxisMotion(ev.caxis.which, ev.caxis.axis, ev.caxis.value);
        break;
      case SDL_CONTROLLERBUTTONUP:
      case SDL_CONTROLLERBUTTONDOWN: {
        const auto pressed = ev.type == SDL_CONTROLLERBUTTONDOWN;
        const auto joystickInstanceId = ev.cbutton.which;
        const auto input = sdlToGamepadInputs.find(ev.cbutton.button);
        if (input == sdlToGamepadInputs.end()) {
          break;
        }

        setInputState(joystickInstanceId, input->second, pressed ? 32767 : 0);

        const auto gamepad = findGamepadByInstanceId(joystickInstanceId);

        if (!gamepad) {
          break;
        }

        m_shortcutEngine.onInput(gamepad->getPlayerIndex(), gamepad.get(), input->second, pressed);

        EventDispatcher::instance().publish(GamepadInputEvent{
            .gamepad = gamepad.get(),
            .playerIndex = gamepad->getPlayerIndex(),
            .input = input->second,
            .pressed = pressed,
        });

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
        spdlog::info("Quitting SDL Input Service");
        SDL_QuitSubSystem(m_sdlServices);
        SDL_Quit();
        return;
      default:
        spdlog::debug("Got an unhandled SDL event {}", ev.type);
        break;
      }
    }
  }

  SDL_QuitSubSystem(m_sdlServices);
  SDL_Quit();

  spdlog::info("Stopping SDL Input Service...");
}

void SDLInputService::stop() {
  m_running = false;
  SDL_Event quitEvent;
  quitEvent.type = SDL_QUIT;
  SDL_PushEvent(&quitEvent);
}

void SDLInputService::changeGamepadOrder(const std::map<int, int> &oldToNewIndex) {
  {
    std::unique_lock lock(m_devicesMutex);
    applyPlayerOrder(oldToNewIndex);
  }

  EventDispatcher::instance().publish(GamepadOrderChangedEvent{});
}

void SDLInputService::applyPlayerOrder(const std::map<int, int> &oldToNewIndex) {
  std::map<int, std::shared_ptr<IGamepad>> newPlayerSlots;

  for (const auto &[oldIndex, newIndex] : oldToNewIndex) {
    if (m_playerSlots.contains(oldIndex)) {
      const auto gamepad = m_playerSlots[oldIndex];
      m_playerSlots.erase(oldIndex);
      newPlayerSlots[newIndex] = gamepad;
      if (gamepad) {
        gamepad->setPlayerIndex(newIndex);
        spdlog::info("Changed player slot for {} to {}", gamepad->getName(), newIndex + 1);
      }
    }
  }

  for (auto i = 0; i < MAX_PLAYERS; ++i) {
    auto gamepad = newPlayerSlots.contains(i) ? newPlayerSlots[i] : nullptr;
    if (gamepad) {
      m_playerSlots[i] = gamepad;
    } else {
      m_playerSlots.erase(i);
    }
  }

  std::map<int, std::map<GamepadInput, bool>> newLastStates;
  for (const auto &[oldIndex, newIndex] : oldToNewIndex) {
    if (const auto states = m_gamepadLastStates.find(oldIndex); states != m_gamepadLastStates.end()) {
      newLastStates[newIndex] = std::move(states->second);
    }
  }

  m_gamepadLastStates = std::move(newLastStates);
}

void SDLInputService::moveGamepad(const int from, const int to) {
  if (from == to || from < 0 || to < 0 || from >= MAX_PLAYERS || to >= MAX_PLAYERS) {
    return;
  }

  {
    std::unique_lock lock(m_devicesMutex);
    const auto moving = m_playerSlots.find(from);
    if (moving == m_playerSlots.end() || moving->second == nullptr) {
      return;
    }

    std::map<int, int> oldToNewIndex;
    for (int i = 0; i < MAX_PLAYERS; ++i) {
      oldToNewIndex[i] = i;
    }

    oldToNewIndex[from] = to;
    if (from < to) {
      for (int i = from + 1; i <= to; ++i) {
        oldToNewIndex[i] = i - 1;
      }
    } else {
      for (int i = to; i < from; ++i) {
        oldToNewIndex[i] = i + 1;
      }
    }

    applyPlayerOrder(oldToNewIndex);
  }

  EventDispatcher::instance().publish(GamepadOrderChangedEvent{.from = from, .to = to});
}

void SDLInputService::swapGamepads(const int firstIndex, const int secondIndex) {
  if (firstIndex == secondIndex || firstIndex < 0 || secondIndex < 0 || firstIndex >= MAX_PLAYERS ||
      secondIndex >= MAX_PLAYERS) {
    return;
  }

  {
    std::unique_lock lock(m_devicesMutex);
    const auto firstGamepad = m_playerSlots.contains(firstIndex) ? m_playerSlots[firstIndex] : nullptr;
    const auto secondGamepad = m_playerSlots.contains(secondIndex) ? m_playerSlots[secondIndex] : nullptr;

    if (!firstGamepad && !secondGamepad) {
      return;
    }

    m_playerSlots.erase(firstIndex);
    m_playerSlots.erase(secondIndex);

    if (secondGamepad) {
      assignToSlot(firstIndex, secondGamepad);
    }

    if (firstGamepad) {
      assignToSlot(secondIndex, firstGamepad);
    }
  }

  EventDispatcher::instance().publish(GamepadOrderChangedEvent{});
}

bool SDLInputService::preferGamepadOverKeyboard() const { return m_preferGamepadOverKeyboard; }

void SDLInputService::setPreferGamepadOverKeyboard(const bool prefer) { m_preferGamepadOverKeyboard = prefer; }

void SDLInputService::setKeyboard(std::shared_ptr<IGamepad> keyboard) {
  std::shared_ptr<IGamepad> assigned;
  {
    std::unique_lock lock(m_devicesMutex);
    m_keyboard = std::move(keyboard);
    // The keyboard uses the same profile-resolution and slot-assignment path as
    // any other device (its DeviceType is Keyboard)
    m_keyboard->setProfile(resolveProfileForGamepad(m_keyboard));
    assignPlayerSlot(m_keyboard);
    assigned = m_keyboard;
  }
  publishConnected(assigned);
}

void SDLInputService::setRumble(int port, controls::Motor motor, uint16_t strength) {
  // TODO
}

void SDLInputService::stopAllFeedback() {
  // TODO
}

void SDLInputService::poll() {
  m_polls++;

  const auto setup = m_portSetupSource.getCurrent();
  const std::size_t portCount = setup ? setup->ports.size() : 0;

  std::map<int, DeviceState> slots;

  {
    std::shared_lock lock(m_devicesMutex);
    for (const auto &[index, gamepad] : m_playerSlots) {
      if (gamepad) {
        slots[index] = getDeviceState(gamepad->getInstanceId());
      }
    }
  }

  m_portBuffers.resize(portCount);
  for (std::size_t port = 0; port < portCount; ++port) {
    auto &[layout, values] = m_portBuffers[port];
    const auto &controllerType = setup->ports[port].type;

    layout = controllerType ? m_layouts.find(controllerType.value()) : nullptr;
    values.assign(layout ? layout->size() : 0, 0);

    const auto it = slots.find(port);
    if (!layout || it == slots.end()) {
      continue;
    }

    for (std::size_t i = 0; i < layout->size(); ++i) {
      const auto &[control, part] = layout->valueAt(i);
      values[i] = evaluate(it->second, *controllerType, control, part);
    }
  }
}

controls::ControllerFrame SDLInputService::getFrame(const int port) const {
  if (port < 0 || port >= static_cast<int>(m_portBuffers.size())) {
    return {};
  }

  return {m_portBuffers[port].layout, m_portBuffers[port].values};
}

SDLInputService::DeviceState SDLInputService::getDeviceState(const SDL_JoystickID instanceId) {
  std::lock_guard lock(m_deviceStateMutex);
  const auto it = m_deviceStates.find(instanceId);
  return it != m_deviceStates.end() ? it->second : DeviceState{};
}

int16_t SDLInputService::evaluate(const DeviceState &state, const platforms::ControllerTypeId &controllerType,
                                  const platforms::ControlId &control, controls::Part part) {
  // From the bindings/mappings, get the value of the given controller type, control, part, given the state
  return 0;
}

void SDLInputService::openSdlGamepad(const int deviceIndex) {
  const auto gameController = SDL_GameControllerOpen(deviceIndex);

  if (!gameController) {
    spdlog::error("Failed to open game controller: {}", SDL_GetError());
    return;
  }

  const auto joystick = SDL_GameControllerGetJoystick(gameController);
  auto joystickInstanceId = SDL_JoystickInstanceID(joystick);

  // Dedup against already-open devices (addGamepad takes the lock itself)
  if (findGamepadByInstanceId(joystickInstanceId)) {
    spdlog::debug("Gamepad already exists: {}", joystickInstanceId);
    return;
  }

  addGamepad(std::make_shared<SdlController>(gameController));
}

int SDLInputService::getNextAvailablePlayerIndex() const {
  for (int i = 0; i < MAX_PLAYERS; ++i) {
    if (!m_playerSlots.contains(i) || m_playerSlots.at(i) == nullptr) {
      return i;
    }
  }

  return -1;
}

bool SDLInputService::moveGamepadToPlayerIndex(int oldIndex, int newIndex) {
  if (oldIndex == newIndex || !m_playerSlots.contains(oldIndex) ||
      (m_playerSlots.contains(newIndex) && m_playerSlots[newIndex] != nullptr)) {
    spdlog::warn("Cannot move gamepad from {} "
                 "to {}: invalid indices",
                 oldIndex, newIndex);
    return false;
  }

  m_playerSlots[newIndex] = m_playerSlots[oldIndex];
  m_playerSlots[newIndex]->setPlayerIndex(newIndex);
  m_playerSlots.erase(oldIndex);

  spdlog::info("Moved {} from player slot {} to {}", m_playerSlots[newIndex]->getName(), oldIndex + 1, newIndex + 1);
  return true;
}

void SDLInputService::setInputState(const SDL_JoystickID id, const GamepadInput input, const int16_t value) {
  std::lock_guard lock(m_deviceStateMutex);
  m_deviceStates[id].inputValues[input] = value;
}

} // namespace firelight::input

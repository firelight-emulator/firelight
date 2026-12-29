#include "firelight/event_dispatcher.hpp"

#include <firelight/input/default_bindings.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/shaping.hpp>

#include <algorithm>
#include <set>
#include <spdlog/spdlog.h>

namespace firelight::input {

constexpr int NAV_STICK_THRESHOLD = 8192;

InputServiceImpl::InputServiceImpl(const controls::LayoutRegistry &layouts,
                                   const controls::IPortSetupSource &portSetupSource,
                                   IControllerRepository &gamepadRepository)
    : m_layouts(layouts), m_portSetupSource(portSetupSource), m_gamepadRepository(gamepadRepository) {
  m_keyboardKeyConnection =
      EventDispatcher::instance().subscribe<KeyboardKeyEvent>([this](const KeyboardKeyEvent &event) {
        std::shared_ptr<IGamepad> keyboard;
        {
          std::shared_lock lock(m_devicesMutex);
          keyboard = m_slots.keyboard();
        }

        if (keyboard) {
          setKey(keyboard->getInstanceId(), event.key, event.pressed);
          m_shortcutEngine.onInput(keyboard->getPlayerIndex(), keyboard.get(), *currentBindings(*keyboard),
                                   static_cast<int>(event.key), event.pressed);
        }
      });
}

void InputServiceImpl::setKey(const int instanceId, const Key key, const bool pressed) {
  std::lock_guard lock(m_deviceStateMutex);
  auto &keys = m_deviceStates[instanceId].pressedKeys;
  const auto it = std::ranges::find(keys, key);
  if (pressed && it == keys.end()) {
    keys.push_back(key);
  } else if (!pressed && it != keys.end()) {
    keys.erase(it);
  }
}

void InputServiceImpl::setHotkeysEnabled(const bool enabled, const std::optional<DeviceType> only) {
  std::vector<std::shared_ptr<IGamepad>> devices;
  {
    std::shared_lock lock(m_devicesMutex);
    devices = m_slots.gamepads();
    if (m_slots.keyboard()) {
      devices.push_back(m_slots.keyboard());
    }
  }

  for (const auto &device : devices) {
    if (!only || device->getDeviceType() == *only) {
      m_shortcutEngine.setHotkeysEnabled(device.get(), enabled);
    }
  }
}

void InputServiceImpl::setOnlyPlayerOneHotkeys(const bool onlyPlayerOne) {
  m_shortcutEngine.setOnlyPlayerOneHotkeys(onlyPlayerOne);
}

void InputServiceImpl::setShortcutContext(const int scope) { m_shortcutEngine.setContext(scope); }

void InputServiceImpl::setRumbleScale(const int profileId, const int percent) {
  forEachGamepadUsingProfile(profileId, [percent](IGamepad &gamepad) { gamepad.setRumbleScale(percent); });
}

void InputServiceImpl::setLightColor(const int profileId, const std::optional<uint32_t> rgb) {
  forEachGamepadUsingProfile(profileId, [rgb](IGamepad &gamepad) { gamepad.setLightColor(rgb); });
}

std::string InputServiceImpl::getProfileName(const int profileId) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile ? profile->getName() : std::string{};
}

bool InputServiceImpl::renameProfile(const int profileId, std::string name) {
  return m_gamepadRepository.renameProfile(profileId, std::move(name));
}

bool InputServiceImpl::isKeyboardProfile(const int profileId) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile && profile->isKeyboardProfile();
}

int InputServiceImpl::getGlobalShortcutsProfileId(const DeviceType device) {
  const auto profile = m_gamepadRepository.getGlobalShortcutsProfile(device);
  return profile ? profile->getId() : -1;
}

std::vector<Binding> InputServiceImpl::getBindings(const int profileId, const platforms::ControllerTypeId &type,
                                                   const BindTarget &target) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  if (!profile) {
    return {};
  }

  const auto bindings = profile->effectiveBindings(type);
  const auto it = bindings->find(target);
  return it == bindings->end() ? std::vector<Binding>{} : it->second;
}

bool InputServiceImpl::isDefaultBinding(const int profileId, const platforms::ControllerTypeId &type,
                                        const BindTarget &target) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return !profile || !profile->getOverrides(type).contains(target);
}

void InputServiceImpl::setBindings(const int profileId, const platforms::ControllerTypeId &type,
                                   const BindTarget &target, std::vector<Binding> bindings) {
  if (const auto profile = m_gamepadRepository.getProfile(profileId)) {
    profile->setBindings(type, target, std::move(bindings));
  }
}

void InputServiceImpl::resetBinding(const int profileId, const platforms::ControllerTypeId &type,
                                    const BindTarget &target) {
  if (const auto profile = m_gamepadRepository.getProfile(profileId)) {
    profile->resetBinding(type, target);
  }
}

BindingSet InputServiceImpl::getGameChanges(const int profileId, const std::string &contentHash,
                                            const platforms::ControllerTypeId &type) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile ? profile->getGameOverrides(contentHash, type) : BindingSet{};
}

std::vector<std::string> InputServiceImpl::gamesWithChanges(const int profileId) {
  const auto profile = m_gamepadRepository.getProfile(profileId);
  return profile ? profile->gamesWithOverrides() : std::vector<std::string>{};
}

void InputServiceImpl::setGameBinding(const int profileId, const std::string &contentHash,
                                      const platforms::ControllerTypeId &type, const BindTarget &target,
                                      std::vector<Binding> bindings) {
  if (const auto profile = m_gamepadRepository.getProfile(profileId)) {
    profile->setGameBindings(contentHash, type, target, std::move(bindings));
  }
}

void InputServiceImpl::resetGameBinding(const int profileId, const std::string &contentHash,
                                        const platforms::ControllerTypeId &type, const BindTarget &target) {
  if (const auto profile = m_gamepadRepository.getProfile(profileId)) {
    profile->resetGameBinding(contentHash, type, target);
  }
}

std::shared_ptr<const BindingSet> InputServiceImpl::currentBindings(const IGamepad &gamepad) const {
  const auto profile = gamepad.getProfile();
  if (!profile) {
    return std::make_shared<const BindingSet>();
  }

  const auto setup = m_portSetupSource.getCurrent();
  const auto port = static_cast<std::size_t>(gamepad.getPlayerIndex());
  const auto type = setup && port < setup->ports.size() ? setup->ports[port].type : std::nullopt;

  std::shared_lock lock(m_devicesMutex);
  return profile->effectiveBindings(type.value_or(ANY_CONTROLLER), m_gameHash);
}

void InputServiceImpl::forEachGamepadUsingProfile(const int profileId, const std::function<void(IGamepad &)> &apply) {
  std::shared_lock lock(m_devicesMutex);
  for (const auto &gamepad : m_slots.gamepads()) {
    if (!gamepad) {
      continue;
    }

    const auto profile = gamepad->getProfile();
    if (profile && profile->getId() == profileId) {
      apply(*gamepad);
    }
  }
}

std::shared_ptr<GamepadProfile> InputServiceImpl::resolveProfileForGamepad(const std::shared_ptr<IGamepad> &gamepad) {
  const bool keyboard = gamepad->getDeviceType() == DeviceType::Keyboard;

  if (const auto info = m_gamepadRepository.getDeviceInfo(gamepad->getDeviceIdentifier())) {
    const auto profile = m_gamepadRepository.getProfile(info->profileId);
    if (profile && profile->isKeyboardProfile() == keyboard) {
      return profile;
    }

    if (profile) {
      // Its bindings are keys where the device has buttons, or the other way round, so they'd do nothing
      spdlog::warn("{} was set to use profile {}, which is for {}; giving it its own", gamepad->getName(),
                   profile->getName(), keyboard ? "pads" : "the keyboard");
    }
  }

  const auto baseName = "Default " + gamepad->getName() + " Profile";
  std::shared_ptr<GamepadProfile> profile;
  for (int attempt = 0; attempt < 100 && !profile; ++attempt) {
    const auto name = attempt == 0 ? baseName : baseName + " (" + std::to_string(attempt) + ")";
    profile = m_gamepadRepository.createProfile(name, gamepad->getDeviceType());
  }

  if (profile) {
    m_gamepadRepository.updateDeviceInfo(gamepad->getDeviceIdentifier(),
                                         DeviceInfo{gamepad->getName(), profile->getId()});
  }
  return profile;
}

void InputServiceImpl::publishConnected(const std::shared_ptr<IGamepad> &gamepad) {
  applyFeedback();
  EventDispatcher::instance().publish(GamepadConnectedEvent{gamepad});
}

void InputServiceImpl::publishOrderChanged(const GamepadOrderChangedEvent &event) {
  applyFeedback();
  EventDispatcher::instance().publish(event);
}

void InputServiceImpl::publishDisconnected(const int playerIndex) {
  applyFeedback();
  EventDispatcher::instance().publish(GamepadDisconnectedEvent{playerIndex});
}

int InputServiceImpl::addGamepad(std::shared_ptr<IGamepad> gamepad) {
  {
    std::unique_lock lock(m_devicesMutex);
    gamepad->setProfile(resolveProfileForGamepad(gamepad));
    m_slots.addGamepad(gamepad);
  }

  publishConnected(gamepad);
  return gamepad->getPlayerIndex();
}

void InputServiceImpl::applyGameContext(std::optional<std::string> contentHash, const int platformId) {
  bool orderChanged = false;
  {
    std::unique_lock lock(m_devicesMutex);
    m_gameHash = contentHash.value_or("");

    if (platformId >= 0) {
      const auto sessionIt = m_sessionPreferredTypes.find(platformId);
      const std::optional<int> preferred = sessionIt != m_sessionPreferredTypes.end()
                                               ? std::optional<int>(sessionIt->second)
                                               : m_gamepadRepository.getPlatformPreferredType(platformId);
      if (preferred.has_value()) {
        for (const auto &gamepad : m_slots.gamepads()) {
          if (gamepad && static_cast<int>(gamepad->getType()) == *preferred) {
            orderChanged = m_slots.promoteToPlayerOne(gamepad);
            break;
          }
        }
      }
    }
  }

  if (orderChanged) {
    publishOrderChanged(GamepadOrderChangedEvent{});
  }
}

void InputServiceImpl::clearGameContext() {
  std::unique_lock lock(m_devicesMutex);
  m_gameHash.clear();
}

void InputServiceImpl::setSessionPreferredControllerType(const int platformId, const int gamepadType) {
  std::unique_lock lock(m_devicesMutex);
  if (gamepadType < 0) {
    m_sessionPreferredTypes.erase(platformId);
  } else {
    m_sessionPreferredTypes[platformId] = gamepadType;
  }
}

bool InputServiceImpl::removeGamepadByInstanceId(int instanceId) {
  std::shared_ptr<IGamepad> removed;
  int removedSlot = -1;
  {
    std::unique_lock lock(m_devicesMutex);
    if (const auto result = m_slots.removeGamepad(instanceId)) {
      removed = result->gamepad;
      removedSlot = result->slot;
      removed->disconnect();
    }
  }

  if (removed) {
    spdlog::info("Removing gamepad: {}", instanceId);
    m_shortcutEngine.forgetDevice(removed.get());
    {
      std::lock_guard lock(m_deviceStateMutex);
      m_deviceStates.erase(instanceId);
    }
    publishDisconnected(removedSlot);
  }

  return true;
}

bool InputServiceImpl::removeGamepadByPlayerIndex(int playerIndex) {
  const auto gamepad = getPlayerGamepad(playerIndex);
  if (!gamepad) {
    return true;
  }

  return removeGamepadByInstanceId(gamepad->getInstanceId());
}

std::vector<std::shared_ptr<IGamepad>> InputServiceImpl::listGamepads() {
  std::shared_lock lock(m_devicesMutex);
  auto connectedGamepads = m_slots.gamepads();
  if (m_slots.keyboard()) {
    connectedGamepads.emplace_back(m_slots.keyboard());
  }

  return connectedGamepads;
}

std::shared_ptr<IGamepad> InputServiceImpl::getPlayerGamepad(const int playerIndex) {
  std::shared_lock lock(m_devicesMutex);
  return m_slots.gamepadInSlot(playerIndex);
}

std::shared_ptr<IGamepad> InputServiceImpl::findGamepadByInstanceId(const int instanceId) const {
  std::shared_lock lock(m_devicesMutex);
  return m_slots.find(instanceId);
}

bool InputServiceImpl::hasGamepad(const int instanceId) const { return findGamepadByInstanceId(instanceId) != nullptr; }

std::pair<int16_t, int16_t> InputServiceImpl::getPointerPosition() const { return {m_mouseX.load(), m_mouseY.load()}; }

bool InputServiceImpl::isPressed() const { return m_mousePressed; }

void InputServiceImpl::updateMouseState(double x, double y, bool mousePressed) {
  m_mouseX.store(static_cast<int16_t>(x * 32767));
  m_mouseY.store(static_cast<int16_t>(y * 32767));
  m_mouseOffscreen.store(false);
  m_mousePressed = mousePressed;
}

void InputServiceImpl::nudgeCursor(const int dx, const int dy) {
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

void InputServiceImpl::updateMousePressed(bool mousePressed) { m_mousePressed = mousePressed; }

std::pair<int16_t, int16_t> InputServiceImpl::getRelativeMotion() {
  const int dx = m_mouseRelX.exchange(0);
  const int dy = m_mouseRelY.exchange(0);
  return {static_cast<int16_t>(std::clamp(dx, -32768, 32767)), static_cast<int16_t>(std::clamp(dy, -32768, 32767))};
}

bool InputServiceImpl::isPointerOffscreen() const { return m_mouseOffscreen.load(); }

void InputServiceImpl::updateMouseButtons(const bool left, const bool right, const bool middle) {
  m_mousePressed = left;
  m_mouseRightPressed.store(right);
  m_mouseMiddlePressed.store(middle);
}

void InputServiceImpl::updateMouseMotion(const int dx, const int dy) {
  m_mouseRelX.fetch_add(dx);
  m_mouseRelY.fetch_add(dy);
}

void InputServiceImpl::updateMouseOffscreen(const bool offscreen) { m_mouseOffscreen.store(offscreen); }

namespace {
bool countsAsPressed(const GamepadInput input, const int16_t value) {
  if (input == LeftTrigger || input == RightTrigger) {
    return value >= NAV_STICK_THRESHOLD;
  }

  return value > NAV_STICK_THRESHOLD;
}
} // namespace

void InputServiceImpl::setInput(const int instanceId, const GamepadInput input, const int16_t value) {
  const bool pressed = countsAsPressed(input, value);
  {
    std::lock_guard lock(m_deviceStateMutex);
    auto &state = m_deviceStates[instanceId];
    state.inputValues[input] = value;

    auto &wasPressed = state.pressed[input];
    if (wasPressed == pressed) {
      return;
    }

    wasPressed = pressed;
  }

  const auto gamepad = findGamepadByInstanceId(instanceId);
  if (!gamepad) {
    return;
  }

  m_shortcutEngine.onInput(gamepad->getPlayerIndex(), gamepad.get(), *currentBindings(*gamepad), input, pressed);

  EventDispatcher::instance().publish(GamepadInputEvent{
      .gamepad = gamepad.get(),
      .playerIndex = gamepad->getPlayerIndex(),
      .input = input,
      .pressed = pressed,
  });
}

void InputServiceImpl::changeGamepadOrder(const std::map<int, int> &oldToNewIndex) {
  {
    std::unique_lock lock(m_devicesMutex);
    m_slots.reorder(oldToNewIndex);
  }

  publishOrderChanged(GamepadOrderChangedEvent{});
}

void InputServiceImpl::moveGamepad(const int from, const int to) {
  bool moved;
  {
    std::unique_lock lock(m_devicesMutex);
    moved = m_slots.move(from, to);
  }

  if (moved) {
    publishOrderChanged(GamepadOrderChangedEvent{.from = from, .to = to});
  }
}

void InputServiceImpl::swapGamepads(const int firstIndex, const int secondIndex) {
  bool swapped;
  {
    std::unique_lock lock(m_devicesMutex);
    swapped = m_slots.swap(firstIndex, secondIndex);
  }

  if (swapped) {
    publishOrderChanged(GamepadOrderChangedEvent{});
  }
}

bool InputServiceImpl::preferGamepadOverKeyboard() const {
  std::shared_lock lock(m_devicesMutex);
  return m_slots.preferGamepadOverKeyboard();
}

void InputServiceImpl::setPreferGamepadOverKeyboard(const bool prefer) {
  std::unique_lock lock(m_devicesMutex);
  m_slots.setPreferGamepadOverKeyboard(prefer);
}

void InputServiceImpl::setKeyboard(std::shared_ptr<IGamepad> keyboard) {
  std::shared_ptr<IGamepad> assigned;
  {
    std::unique_lock lock(m_devicesMutex);
    // The keyboard uses the same profile resolution as any other device (its DeviceType is Keyboard)
    keyboard->setProfile(resolveProfileForGamepad(keyboard));
    m_slots.setKeyboard(keyboard);
    assigned = std::move(keyboard);
  }
  
  publishConnected(assigned);
}

void InputServiceImpl::setRumble(const int port, const controls::Motor motor, const uint16_t strength) {
  {
    std::lock_guard lock(m_feedbackMutex);
    auto &rumble = m_portRumble[port];
    auto &level = motor == controls::Motor::Strong ? rumble.strong : rumble.weak;
    if (level == strength) {
      return;
    }
    level = strength;
  }

  applyFeedback();
}

void InputServiceImpl::stopAllFeedback() {
  {
    std::lock_guard lock(m_feedbackMutex);
    m_portRumble.clear();
  }

  applyFeedback();
}

void InputServiceImpl::resendRumble() {
  std::shared_lock devicesLock(m_devicesMutex);
  std::lock_guard sentLock(m_sentRumbleMutex);
  for (const auto &[instanceId, rumble] : m_sentRumble) {
    if (const auto gamepad = m_slots.find(instanceId)) {
      gamepad->setRumble(rumble.strong, rumble.weak);
    }
  }
}

void InputServiceImpl::applyFeedback() {
  std::map<int, Rumble> portRumble;
  {
    std::lock_guard lock(m_feedbackMutex);
    portRumble = m_portRumble;
  }

  // Held while calling pads, because removing a pad closes it under the exclusive lock
  std::shared_lock devicesLock(m_devicesMutex);

  std::map<int, std::shared_ptr<IGamepad>> pads;
  for (const auto &gamepad : m_slots.gamepads()) {
    pads[gamepad->getInstanceId()] = gamepad;
  }

  if (m_slots.keyboard()) {
    pads[m_slots.keyboard()->getInstanceId()] = m_slots.keyboard();
  }

  std::map<int, Rumble> wanted;
  for (const auto &[slot, gamepad] : m_slots.occupiedSlots()) {
    if (const auto it = portRumble.find(slot); gamepad && it != portRumble.end()) {
      wanted[gamepad->getInstanceId()] = it->second;
    }
  }

  std::lock_guard sentLock(m_sentRumbleMutex);
  std::erase_if(m_sentRumble, [&pads](const auto &entry) { return !pads.contains(entry.first); });

  for (const auto &[instanceId, gamepad] : pads) {
    const auto it = wanted.find(instanceId);
    const Rumble want = it != wanted.end() ? it->second : Rumble{};
    const auto sentIt = m_sentRumble.find(instanceId);
    const Rumble sent = sentIt != m_sentRumble.end() ? sentIt->second : Rumble{};
    if (want == sent) {
      continue;
    }

    gamepad->setRumble(want.strong, want.weak);
    if (want == Rumble{}) {
      m_sentRumble.erase(instanceId);
    } else {
      m_sentRumble[instanceId] = want;
    }
  }
}

namespace {
constexpr int MOUSE_ONLY = -1; // instance id for a port only the mouse plays

bool usesMouse(const controls::ControllerLayout &layout) {
  for (std::size_t i = 0; i < layout.size(); ++i) {
    const auto kind = layout.valueAt(i).kind;
    if (kind == platforms::ControlKind::Pointer || kind == platforms::ControlKind::Relative) {
      return true;
    }
  }

  return false;
}
} // namespace

void InputServiceImpl::poll() {
  m_polls++;

  if (const auto now = std::chrono::steady_clock::now(); now - m_lastRumbleResend >= RUMBLE_RESEND_INTERVAL) {
    m_lastRumbleResend = now;
    resendRumble();
  }

  const auto setup = m_portSetupSource.getCurrent();
  const std::size_t portCount = setup ? setup->ports.size() : 0;

  struct PortDevice {
    int instanceId = -1;
    DeviceState state;
    std::shared_ptr<const BindingSet> bindings;
  };
  std::map<std::size_t, PortDevice> devices;

  {
    std::shared_lock lock(m_devicesMutex);
    for (const auto &[index, gamepad] : m_slots.occupiedSlots()) {
      if (!gamepad || index < 0 || static_cast<std::size_t>(index) >= portCount) {
        continue;
      }

      const auto &type = setup->ports[index].type;
      if (!type) {
        continue;
      }

      const auto profile = gamepad->getProfile();
      auto bindings = profile ? profile->effectiveBindings(*type, m_gameHash)
                              : std::make_shared<const BindingSet>(defaultBindings(*type, gamepad->getDeviceType()));
      auto state = getDeviceState(gamepad->getInstanceId());
      std::erase_if(state.inputValues, [&](const auto &entry) { return gamepad->isSuppressed(entry.first); });
      std::erase_if(state.pressedKeys, [&](const Key key) { return gamepad->isSuppressed(static_cast<int>(key)); });
      shapeSticks(state, profile ? profile->getDefaultAnalogSettings() : AnalogSettings{});
      devices[index] = {gamepad->getInstanceId(), std::move(state), std::move(bindings)};
    }
  }

  // The one mouse drives the first port with something to aim or move
  const auto mouse = takeMouseState();
  bool mouseGiven = false;

  std::set<int> seen;
  m_portBuffers.resize(portCount);
  for (std::size_t port = 0; port < portCount; ++port) {
    auto &[layout, values] = m_portBuffers[port];
    const auto &controllerType = setup->ports[port].type;

    layout = controllerType ? m_layouts.find(controllerType.value()) : nullptr;
    values.assign(layout ? layout->size() : 0, 0);
    if (!layout) {
      continue;
    }

    auto it = devices.find(port);
    if (!mouseGiven && usesMouse(*layout)) {
      mouseGiven = true;
      if (it == devices.end()) {
        const auto bindings = std::make_shared<const BindingSet>(defaultBindings(*controllerType, DeviceType::Gamepad));
        it = devices.emplace(port, PortDevice{MOUSE_ONLY, {}, bindings}).first;
      }

      it->second.state.mouse = mouse;
    }

    if (it == devices.end()) {
      continue;
    }

    const auto &device = it->second;
    seen.insert(device.instanceId);
    for (std::size_t i = 0; i < layout->size(); ++i) {
      values[i] = evaluate(device.instanceId, device.state, *device.bindings, layout->valueAt(i), m_bindingMemories,
                           m_polls);
    }
  }

  std::erase_if(m_bindingMemories, [&seen](const auto &entry) { return !seen.contains(std::get<0>(entry.first)); });
}

controls::ControllerFrame InputServiceImpl::getFrame(const int port) const {
  if (port < 0 || port >= static_cast<int>(m_portBuffers.size())) {
    return {};
  }

  return {m_portBuffers[port].layout, m_portBuffers[port].values};
}

MouseState InputServiceImpl::takeMouseState() {
  MouseState mouse;
  if (!m_mouseOffscreen) {
    mouse.position = std::pair{m_mouseX.load(), m_mouseY.load()};
  }

  mouse.buttons = {m_mousePressed.load(), m_mouseRightPressed.load(), m_mouseMiddlePressed.load()};
  std::tie(mouse.motionX, mouse.motionY) = getRelativeMotion();

  return mouse;
}

DeviceState InputServiceImpl::getDeviceState(const int instanceId) {
  std::lock_guard lock(m_deviceStateMutex);
  const auto it = m_deviceStates.find(instanceId);

  return it != m_deviceStates.end() ? it->second : DeviceState{};
}

} // namespace firelight::input

#include "controller_settings_applier.hpp"

#include "../emulation/emulation_service.hpp"

#include <firelight/input/gamepad_profile.hpp>
#include <firelight/settings/settings_catalog.hpp>

#include <algorithm>
#include <set>
#include <stdexcept>

namespace firelight::input {

namespace {
constexpr auto RUMBLE_STRENGTH_KEY = "rumble-strength";
constexpr auto FULL_STRENGTH = 100;

std::string rumbleStrengthDefault() {
  const auto &catalog = settings::SettingsCatalog::instance();
  if (!catalog.isControllerSetting(RUMBLE_STRENGTH_KEY)) {
    throw std::runtime_error(std::string("Controller setting not found in catalog: ") + RUMBLE_STRENGTH_KEY);
  }

  return catalog.findByKey(RUMBLE_STRENGTH_KEY)->defaultValue;
}

int parsePercent(const std::string &value) {
  try {
    return std::clamp(std::stoi(value), 0, FULL_STRENGTH);
  } catch (const std::exception &) {
    return FULL_STRENGTH;
  }
}
} // namespace

ControllerSettingsApplier::ControllerSettingsApplier(InputService &inputService,
                                                     settings::SettingsService &settingsService)
    : m_inputService(inputService), m_settingsService(settingsService),
      m_rumbleStrengthDefault(rumbleStrengthDefault()) {
  auto &dispatcher = EventDispatcher::instance();

  m_settingChangedConnection = dispatcher.subscribe<settings::ControllerSettingChangedEvent>(
      [this](const settings::ControllerSettingChangedEvent &event) {
        if (event.key == RUMBLE_STRENGTH_KEY) {
          refresh();
        }
      });

  m_settingResetConnection = dispatcher.subscribe<settings::ControllerSettingResetEvent>(
      [this](const settings::ControllerSettingResetEvent &event) {
        if (event.key == RUMBLE_STRENGTH_KEY) {
          refresh();
        }
      });

  m_gamepadConnectedConnection =
      dispatcher.subscribe<GamepadConnectedEvent>([this](const GamepadConnectedEvent &event) {
        // A new pad hasn't been sent anything yet, even if its profile has
        if (event.gamepad && event.gamepad->getProfile()) {
          std::lock_guard lock(m_mutex);
          m_sentPercentByProfileId.erase(event.gamepad->getProfile()->getId());
        }

        refresh();
      });

  m_emulationStartedConnection =
      dispatcher.subscribe<emulation::EmulationStartedEvent>([this](const emulation::EmulationStartedEvent &event) {
        {
          std::lock_guard lock(m_mutex);
          m_contentHash = event.contentHash;
          m_sentPercentByProfileId.clear();
        }

        refresh();
      });

  m_emulationStoppedConnection =
      dispatcher.subscribe<emulation::EmulationStoppedEvent>([this](const emulation::EmulationStoppedEvent &) {
        {
          std::lock_guard lock(m_mutex);
          m_contentHash.clear();
          m_sentPercentByProfileId.clear();
        }

        refresh();
      });

  refresh();
}

void ControllerSettingsApplier::refresh() {
  std::lock_guard lock(m_mutex);

  std::set<int> profileIds;
  for (const auto &gamepad : m_inputService.listGamepads()) {
    if (const auto profile = gamepad ? gamepad->getProfile() : nullptr) {
      profileIds.insert(profile->getId());
    }
  }

  for (const auto profileId : profileIds) {
    const auto percent =
        parsePercent(m_settingsService.getControllerEffectiveValue(m_contentHash, profileId, RUMBLE_STRENGTH_KEY)
                         .value_or(m_rumbleStrengthDefault));

    const auto sent = m_sentPercentByProfileId.find(profileId);
    if (sent == m_sentPercentByProfileId.end() || sent->second != percent) {
      m_inputService.setRumbleScale(profileId, percent);
      m_sentPercentByProfileId[profileId] = percent;
    }
  }
}

} // namespace firelight::input

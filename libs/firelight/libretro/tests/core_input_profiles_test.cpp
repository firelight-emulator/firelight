#include "fake_controller_input.hpp"
#include "libretro/libretro.h"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/cores/platform_cores.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/platforms/platform_id.hpp>

#include <algorithm>
#include <array>
#include <gtest/gtest.h>
#include <map>
#include <optional>
#include <set>
#include <tuple>

using namespace firelight;
using namespace firelight::libretro;

namespace {

constexpr std::array CORES_WITH_PROFILES = {
    "gambatte_libretro",           "mgba_libretro",           "fceumm_libretro",
    "snes9x_libretro",             "genesis_plus_gx_libretro", "mednafen_supergrafx_libretro",
    "mednafen_wswan_libretro",     "mednafen_ngp_libretro",   "pokemini_libretro",
    "mupen64plus_next_libretro",   "ppsspp_libretro",         "melondsds_libretro"};

class NoCore final : public ICoreControl {
public:
  void setControllerPortDevice(const unsigned port, const unsigned device) override { devices[port] = device; }
  std::map<unsigned, unsigned> devices;
};

class ProfileReader {
public:
  ProfileReader(const std::string &core, const std::string &type, const std::size_t ports = 1)
      : m_ports(setup(type, ports)), m_adapter(*inputProfileForCore(core), m_layouts, m_input, m_ports) {
    for (std::size_t port = 0; port < ports; ++port) {
      m_input.plugIn(static_cast<int>(port), type);
    }
  }

  int16_t joypadWhenHeld(const std::string &control, const unsigned id, const int port = 0) {
    m_input.hold(port, control);
    m_adapter.beginFrame(m_core);
    return m_adapter.getState(port, RETRO_DEVICE_JOYPAD, 0, id);
  }

  void hold(const std::string &control, const int16_t value = 1,
            const controls::Part part = controls::Part::Value, const int port = 0) {
    m_input.hold(port, control, value, part);
  }

  int16_t read(const unsigned device, const unsigned index, const unsigned id, const unsigned port = 0) {
    m_adapter.beginFrame(m_core);
    return m_adapter.getState(port, device, index, id);
  }

  [[nodiscard]] std::optional<std::string> pinned(const std::string &key) const { return m_adapter.pinnedOption(key); }

  NoCore m_core;

private:
  static controls::PortSetup setup(const std::string &type, const std::size_t ports) {
    controls::PortSetup result;
    result.ports.assign(ports, {platforms::ControllerTypeId{type}});
    return result;
  }

  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  FakeControllerInput m_input{m_layouts};
  controls::FixedPortSetupSource m_ports;
  CoreInputAdapter m_adapter;
};

} // namespace

TEST(CoreInputProfilesTest, EachCoreWithAProfileIsFound) {
  for (const auto *core : CORES_WITH_PROFILES) {
    EXPECT_TRUE(inputProfileForCore(core).has_value()) << core;
  }
}

TEST(CoreInputProfilesTest, ACoreWithoutAProfileHasNone) {
  EXPECT_FALSE(inputProfileForCore("made_up_libretro").has_value());
}

TEST(CoreInputProfilesTest, EveryControlOfEveryDeviceIsMapped) {
  for (const auto *core : CORES_WITH_PROFILES) {
    const auto profile = inputProfileForCore(core);
    ASSERT_TRUE(profile.has_value()) << core;
    for (const auto &device : profile->devices) {
      // PSP is hidden in PlatformService, so its pad isn't in the catalog
      if (device.type.value == "psp.pad") {
        continue;
      }

      const auto *type = platforms::findControllerType(device.type);
      ASSERT_NE(type, nullptr) << core << " " << device.type.value;

      std::set<std::string> mapped;
      for (const auto &encoding : device.encodings) {
        mapped.insert(encoding.control.value);
      }
      std::set<std::string> controls;
      for (const auto &control : type->controls) {
        controls.insert(control.id.value);
      }
      EXPECT_EQ(mapped, controls) << core << " " << device.type.value;
    }
  }
}

TEST(CoreInputProfilesTest, NoTwoControlsOfADeviceShareARetroPadQuestion) {
  for (const auto *core : CORES_WITH_PROFILES) {
    const auto profile = inputProfileForCore(core);
    ASSERT_TRUE(profile.has_value()) << core;
    for (const auto &device : profile->devices) {
      std::set<std::tuple<unsigned, unsigned, unsigned>> queries;
      for (const auto &[control, part, query, inverted] : device.encodings) {
        EXPECT_TRUE(queries.insert({query.device, query.index, query.id}).second)
            << core << " " << device.type.value << " " << control.value;
      }
    }
  }
}

TEST(CoreInputProfilesTest, EveryPlatformsDefaultPadIsInItsCoresProfile) {
  for (const auto &platform : platforms::listPlatforms()) {
    const auto profile = inputProfileForCore(coreNameForPlatform(static_cast<int>(platform.id)));
    if (!profile || platform.controllerTypes.empty()) {
      continue;
    }
    EXPECT_NE(profile->findDevice(platform.controllerTypes.front().typeId), nullptr) << platform.slug;
  }
}

TEST(CoreInputProfilesTest, SuperGrafxRunsOnTheSuperGrafxCore) {
  EXPECT_EQ(coreNameForPlatform(platforms::PLATFORM_ID_SUPERGRAFX), "mednafen_supergrafx_libretro");
}

TEST(CoreInputProfilesTest, ASecondPlayerIsPluggedInOnAConsoleWithTwoPorts) {
  ProfileReader nes("fceumm_libretro", "nes.pad", 2);

  EXPECT_EQ(nes.joypadWhenHeld("a", RETRO_DEVICE_ID_JOYPAD_A, 1), 1);
  EXPECT_NE(nes.m_core.devices.at(1), static_cast<unsigned>(RETRO_DEVICE_NONE));
}

TEST(CoreInputProfilesTest, AHandheldLeavesASecondPortUnplugged) {
  ProfileReader gba("mgba_libretro", "gba.pad", 2);

  EXPECT_EQ(gba.joypadWhenHeld("a", RETRO_DEVICE_ID_JOYPAD_A, 1), 0);
  EXPECT_EQ(gba.m_core.devices.at(1), static_cast<unsigned>(RETRO_DEVICE_NONE));
}

// One mapping per core, from the core's own input descriptors, so a table wired to the wrong buttons fails
TEST(CoreInputProfilesTest, ButtonsReachTheRetroPadButtonTheCoreReads) {
  struct Case {
    const char *core;
    const char *type;
    const char *control;
    unsigned retroId;
  };
  for (const auto &[core, type, control, retroId] : std::initializer_list<Case>{
           {"mgba_libretro", "gba.pad", "l", RETRO_DEVICE_ID_JOYPAD_L},
           {"fceumm_libretro", "nes.pad", "b", RETRO_DEVICE_ID_JOYPAD_B},
           {"snes9x_libretro", "snes.pad", "y", RETRO_DEVICE_ID_JOYPAD_Y},
           {"genesis_plus_gx_libretro", "md.pad6", "c", RETRO_DEVICE_ID_JOYPAD_A},
           {"genesis_plus_gx_libretro", "md.pad6", "x", RETRO_DEVICE_ID_JOYPAD_L},
           {"genesis_plus_gx_libretro", "md.pad6", "mode", RETRO_DEVICE_ID_JOYPAD_SELECT},
           {"genesis_plus_gx_libretro", "sms.pad", "1", RETRO_DEVICE_ID_JOYPAD_B},
           {"genesis_plus_gx_libretro", "sms.pad", "pause", RETRO_DEVICE_ID_JOYPAD_START},
           {"genesis_plus_gx_libretro", "gg.pad", "2", RETRO_DEVICE_ID_JOYPAD_A},
           {"genesis_plus_gx_libretro", "sg.pad", "pause", RETRO_DEVICE_ID_JOYPAD_START},
           {"mednafen_supergrafx_libretro", "pce.pad6", "iii", RETRO_DEVICE_ID_JOYPAD_Y},
           {"mednafen_supergrafx_libretro", "pce.pad6", "mode", RETRO_DEVICE_ID_JOYPAD_L2},
           {"mednafen_supergrafx_libretro", "pce.pad6", "run", RETRO_DEVICE_ID_JOYPAD_START},
           {"mednafen_wswan_libretro", "ws.pad", "x2", RETRO_DEVICE_ID_JOYPAD_RIGHT},
           {"mednafen_wswan_libretro", "ws.pad", "y1", RETRO_DEVICE_ID_JOYPAD_R2},
           {"mednafen_wswan_libretro", "ws.pad", "y4", RETRO_DEVICE_ID_JOYPAD_L},
           {"mednafen_wswan_libretro", "ws.pad", "vertical_x1", RETRO_DEVICE_ID_JOYPAD_Y},
           {"mednafen_wswan_libretro", "ws.pad", "vertical_x2", RETRO_DEVICE_ID_JOYPAD_X},
           {"mednafen_wswan_libretro", "ws.pad", "rotate", RETRO_DEVICE_ID_JOYPAD_SELECT},
           {"mednafen_ngp_libretro", "ngp.pad", "a", RETRO_DEVICE_ID_JOYPAD_B},
           {"mednafen_ngp_libretro", "ngp.pad", "option", RETRO_DEVICE_ID_JOYPAD_START},
           {"pokemini_libretro", "pkmn.pad", "shake", RETRO_DEVICE_ID_JOYPAD_L},
           {"pokemini_libretro", "pkmn.pad", "power", RETRO_DEVICE_ID_JOYPAD_SELECT},
           {"mupen64plus_next_libretro", "n64.pad", "c_up", RETRO_DEVICE_ID_JOYPAD_X},
           {"mupen64plus_next_libretro", "n64.pad", "c_down", RETRO_DEVICE_ID_JOYPAD_A},
           {"mupen64plus_next_libretro", "n64.pad", "z", RETRO_DEVICE_ID_JOYPAD_L2},
           {"mupen64plus_next_libretro", "n64.pad", "l", RETRO_DEVICE_ID_JOYPAD_SELECT},
           {"mupen64plus_next_libretro", "n64.pad", "a", RETRO_DEVICE_ID_JOYPAD_B},
           // {"ppsspp_libretro", "psp.pad", "circle", RETRO_DEVICE_ID_JOYPAD_A},
           // {"ppsspp_libretro", "psp.pad", "square", RETRO_DEVICE_ID_JOYPAD_Y},
           {"melondsds_libretro", "nds.pad", "mic", RETRO_DEVICE_ID_JOYPAD_L2},
           {"melondsds_libretro", "nds.pad", "lid", RETRO_DEVICE_ID_JOYPAD_L3},
           {"melondsds_libretro", "nds.pad", "next_screen_layout", RETRO_DEVICE_ID_JOYPAD_R2},
           {"melondsds_libretro", "nds.pad", "touch_cursor_press", RETRO_DEVICE_ID_JOYPAD_R3},
       }) {
    ProfileReader reader(core, type);
    EXPECT_EQ(reader.joypadWhenHeld(control, retroId), 1) << core << " " << type << " " << control;
  }
}

TEST(CoreInputProfilesTest, TheN64StickIsTheLeftAnalogStick) {
  ProfileReader n64("mupen64plus_next_libretro", "n64.pad");
  n64.hold("stick", 32767, controls::Part::X);
  n64.hold("stick", -32767, controls::Part::Y);

  EXPECT_EQ(n64.read(RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X), 32767);
  EXPECT_EQ(n64.read(RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_Y), -32767);
  EXPECT_EQ(n64.read(RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X), 0);
}

// TEST(CoreInputProfilesTest, ThePspNubIsTheLeftAnalogStick) {
//   ProfileReader psp("ppsspp_libretro", "psp.pad");
//   psp.hold("stick", -20000, controls::Part::X);
//
//   EXPECT_EQ(psp.read(RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X), -20000);
// }

TEST(CoreInputProfilesTest, MupenIsPinnedToTheOptionsItsTableAssumes) {
  const ProfileReader n64("mupen64plus_next_libretro", "n64.pad");

  EXPECT_EQ(n64.pinned("mupen64plus-alt-map"), "True");
  EXPECT_EQ(n64.pinned("mupen64plus-astick-deadzone"), "0");
  EXPECT_EQ(n64.pinned("mupen64plus-astick-sensitivity"), "100");
  EXPECT_EQ(n64.pinned("mupen64plus-rdp-plugin"), std::nullopt);
}

TEST(CoreInputProfilesTest, TouchingTheDsScreenSendsThePointer) {
  ProfileReader ds("melondsds_libretro", "nds.pad");
  ds.hold("touchscreen", 1200, controls::Part::X);
  ds.hold("touchscreen", -800, controls::Part::Y);
  ds.hold("touch");

  EXPECT_EQ(ds.read(RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_X), 1200);
  EXPECT_EQ(ds.read(RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_Y), -800);
  EXPECT_EQ(ds.read(RETRO_DEVICE_POINTER, 0, RETRO_DEVICE_ID_POINTER_PRESSED), 1);
}

TEST(CoreInputProfilesTest, TheDsTouchCursorIsTheRightAnalogStick) {
  ProfileReader ds("melondsds_libretro", "nds.pad");
  ds.hold("touch_cursor", 32767, controls::Part::X);

  EXPECT_EQ(ds.read(RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_RIGHT, RETRO_DEVICE_ID_ANALOG_X), 32767);
}

TEST(CoreInputProfilesTest, ClosingTheDsLidHoldsOnlyL3) {
  ProfileReader ds("melondsds_libretro", "nds.pad");
  ds.hold("lid");

  EXPECT_EQ(ds.read(RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK), 1 << RETRO_DEVICE_ID_JOYPAD_L3);
}

TEST(CoreInputProfilesTest, TheDsMicrophoneIsHeardThroughFirelightAlone) {
  const ProfileReader ds("melondsds_libretro", "nds.pad");

  EXPECT_EQ(ds.pinned("melonds_mic_input"), "microphone");
  EXPECT_EQ(ds.pinned("melonds_mic_input_active"), "always");
  EXPECT_EQ(ds.pinned("melonds_show_mic_state"), "disabled");
}

TEST(CoreInputProfilesTest, EveryMicrophoneControlIsOnOneOfTheCoresDevices) {
  for (const auto *core : CORES_WITH_PROFILES) {
    const auto profile = inputProfileForCore(core);
    ASSERT_TRUE(profile.has_value()) << core;
    if (!profile->microphoneControl) {
      continue;
    }

    EXPECT_TRUE(std::ranges::any_of(profile->devices, [&](const PortDevice &device) {
      return std::ranges::any_of(
          device.encodings, [&](const Encoding &encoding) { return encoding.control == *profile->microphoneControl; });
    })) << core;
  }
}

TEST(CoreInputProfilesTest, EveryControllerTypeOfAPlatformIsInItsCoresProfile) {
  for (const auto &platform : platforms::listPlatforms()) {
    const auto profile = inputProfileForCore(coreNameForPlatform(static_cast<int>(platform.id)));
    if (!profile) {
      continue;
    }
    for (const auto &type : platform.controllerTypes) {
      EXPECT_NE(profile->findDevice(type.typeId), nullptr) << platform.slug << " " << type.typeId.value;
    }
  }
}

namespace {

struct Gun {
  const char *core;
  const char *type;
  unsigned port;
  unsigned retroDevice;
  const char *trigger;
};

constexpr std::array GUNS = {
    Gun{"fceumm_libretro", "nes.zapper", 0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_MOUSE, 0), "trigger"},
    Gun{"snes9x_libretro", "snes.super_scope", 1, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0), "fire"},
    Gun{"genesis_plus_gx_libretro", "sms.light_phaser", 0, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 0),
        "trigger"},
    Gun{"genesis_plus_gx_libretro", "md.menacer", 1, RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_LIGHTGUN, 1), "trigger"},
};

} // namespace

TEST(CoreInputProfilesTest, AGunIsPluggedInAsTheCoresGun) {
  for (const auto &[core, type, port, retroDevice, trigger] : GUNS) {
    ProfileReader gun(core, type, 2);
    gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER, port);

    EXPECT_EQ(gun.m_core.devices.at(port), retroDevice) << type;
  }
}

TEST(CoreInputProfilesTest, AGunsAimAndTriggerAreTheLightGunsScreenPositionAndTrigger) {
  for (const auto &[core, type, port, retroDevice, trigger] : GUNS) {
    ProfileReader gun(core, type, 2);
    gun.hold("aim", 1200, controls::Part::X, static_cast<int>(port));
    gun.hold("aim", -900, controls::Part::Y, static_cast<int>(port));
    gun.hold("aim", 1, controls::Part::OnScreen, static_cast<int>(port));
    gun.hold(trigger, 1, controls::Part::Value, static_cast<int>(port));

    EXPECT_EQ(gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_X, port), 1200) << type;
    EXPECT_EQ(gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_SCREEN_Y, port), -900) << type;
    EXPECT_EQ(gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER, port), 1) << type;
    EXPECT_EQ(gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN, port), 0) << type;
  }
}

TEST(CoreInputProfilesTest, AGunAimedOffTheGameIsOffScreen) {
  for (const auto &[core, type, port, retroDevice, trigger] : GUNS) {
    ProfileReader gun(core, type, 2);

    EXPECT_EQ(gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_IS_OFFSCREEN, port), 1) << type;
  }
}

TEST(CoreInputProfilesTest, TheSuperScopeAndMenacerOnlyGoInTheSecondPort) {
  for (const auto *type : {"snes.super_scope", "md.menacer"}) {
    ProfileReader gun(std::string(type) == "snes.super_scope" ? "snes9x_libretro" : "genesis_plus_gx_libretro", type,
                      2);
    gun.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_TRIGGER);

    EXPECT_EQ(gun.m_core.devices.at(0), static_cast<unsigned>(RETRO_DEVICE_NONE)) << type;
  }
}

TEST(CoreInputProfilesTest, TheSuperScopeAndMenacerButtonsAreTheLightGunsOtherButtons) {
  ProfileReader scope("snes9x_libretro", "snes.super_scope", 2);
  scope.hold("cursor", 1, controls::Part::Value, 1);
  scope.hold("turbo", 1, controls::Part::Value, 1);
  scope.hold("pause", 1, controls::Part::Value, 1);

  EXPECT_EQ(scope.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_CURSOR, 1), 1);
  EXPECT_EQ(scope.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_TURBO, 1), 1);
  EXPECT_EQ(scope.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_START, 1), 1);

  ProfileReader menacer("genesis_plus_gx_libretro", "md.menacer", 2);
  menacer.hold("b", 1, controls::Part::Value, 1);

  EXPECT_EQ(menacer.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_AUX_A, 1), 1);
  EXPECT_EQ(menacer.read(RETRO_DEVICE_LIGHTGUN, 0, RETRO_DEVICE_ID_LIGHTGUN_AUX_B, 1), 0);
}

TEST(CoreInputProfilesTest, AMouseIsTheCoresRelativeMouse) {
  for (const auto *core : {"snes9x_libretro", "genesis_plus_gx_libretro"}) {
    const std::string type = std::string(core) == "snes9x_libretro" ? "snes.mouse" : "md.mouse";
    ProfileReader mouse(core, type);
    mouse.hold("motion", 5, controls::Part::X);
    mouse.hold("motion", -3, controls::Part::Y);
    mouse.hold("right");

    EXPECT_EQ(mouse.read(RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_X), 5) << core;
    EXPECT_EQ(mouse.read(RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_Y), -3) << core;
    EXPECT_EQ(mouse.read(RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_RIGHT), 1) << core;
    EXPECT_EQ(mouse.m_core.devices.at(0), static_cast<unsigned>(RETRO_DEVICE_MOUSE)) << core;
  }
}

// Genesis Plus GX reads the mouse's middle button from the wheel and its Start button from the middle button
TEST(CoreInputProfilesTest, TheGenesisMouseStartIsTheMiddleButton) {
  ProfileReader mouse("genesis_plus_gx_libretro", "md.mouse");
  mouse.hold("start");

  EXPECT_EQ(mouse.read(RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_MIDDLE), 1);
  EXPECT_EQ(mouse.read(RETRO_DEVICE_MOUSE, 0, RETRO_DEVICE_ID_MOUSE_WHEELDOWN), 0);
}

TEST(CoreInputProfilesTest, EachCoresGunModeIsPinnedToTheLightGun) {
  EXPECT_EQ(ProfileReader("fceumm_libretro", "nes.pad").pinned("fceumm_zapper_mode"), "clightgun");
  EXPECT_EQ(ProfileReader("snes9x_libretro", "snes.pad").pinned("snes9x_lightgun_mode"), "Lightgun");
  EXPECT_EQ(ProfileReader("genesis_plus_gx_libretro", "md.pad6").pinned("genesis_plus_gx_gun_input"), "lightgun");
}

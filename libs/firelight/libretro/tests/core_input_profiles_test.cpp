#include "fake_controller_input.hpp"
#include "libretro/libretro.h"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/cores/platform_cores.hpp>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>
#include <map>
#include <set>
#include <tuple>

using namespace firelight;
using namespace firelight::libretro;

namespace {

constexpr std::array CORES_WITH_PROFILES = {
    "gambatte_libretro",           "mgba_libretro",           "fceumm_libretro",
    "snes9x_libretro",             "genesis_plus_gx_libretro", "mednafen_supergrafx_libretro",
    "mednafen_wswan_libretro",     "mednafen_ngp_libretro",   "pokemini_libretro"};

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
  EXPECT_FALSE(inputProfileForCore("mupen64plus_next_libretro").has_value());
}

TEST(CoreInputProfilesTest, EveryControlOfEveryDeviceIsMapped) {
  for (const auto *core : CORES_WITH_PROFILES) {
    const auto profile = inputProfileForCore(core);
    ASSERT_TRUE(profile.has_value()) << core;
    for (const auto &device : profile->devices) {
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
      for (const auto &[control, part, query] : device.encodings) {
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
       }) {
    ProfileReader reader(core, type);
    EXPECT_EQ(reader.joypadWhenHeld(control, retroId), 1) << core << " " << type << " " << control;
  }
}

#include "fake_controller_input.hpp"
#include "libretro/libretro.h"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>
#include <firelight/libretro/core_input_adapter.hpp>
#include <firelight/libretro/core_input_profiles.hpp>
#include <set>

using namespace firelight;
using namespace firelight::libretro;

namespace {

class RecordingCore final : public ICoreControl {
public:
  void setControllerPortDevice(const unsigned port, const unsigned device) override {
    portDevices[port] = device;
    ++calls;
  }

  std::map<unsigned, unsigned> portDevices;
  int calls = 0;
};

controls::PortSetup setupWith(const std::string &type) { return {.ports = {{platforms::ControllerTypeId{type}}}}; }

class GambatteAdapterTest : public testing::Test {
protected:
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  FakeControllerInput m_input{m_layouts};
  controls::FixedPortSetupSource m_ports{setupWith("gb.builtin")};
  RecordingCore m_core;
  CoreInputAdapter m_adapter{gambatteInputProfile(), m_layouts, m_input, m_ports};

  void SetUp() override { m_input.plugIn(0, "gb.builtin"); }

  void runFrame() {
    m_adapter.beginFrame(m_core);
    m_adapter.poll();
  }

  int16_t joypad(const unsigned id, const unsigned port = 0) {
    return m_adapter.getState(port, RETRO_DEVICE_JOYPAD, 0, id);
  }
};

} // namespace

TEST(CoreInputAdapterTest, AQuestionTwoControlsAnswerReadsWhenEitherIsHeld) {
  controls::LayoutRegistry layouts{platforms::controllerTypes()};
  FakeControllerInput input{layouts};
  controls::FixedPortSetupSource ports{setupWith("gb.builtin")};
  RecordingCore core;
  const RetropadInputQueryValues a{RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A};
  CoreInputAdapter adapter{{.devices = {{.type = {"gb.builtin"},
                                         .retroDevice = RETRO_DEVICE_JOYPAD,
                                         .ports = {0},
                                         .encodings = {{{"a"}, controls::Part::Value, a},
                                                       {{"b"}, controls::Part::Value, a}}}}},
                           layouts, input, ports};
  input.plugIn(0, "gb.builtin");

  for (const auto *control : {"a", "b"}) {
    input.plugIn(0, "gb.builtin");
    input.hold(0, control);
    adapter.beginFrame(core);

    EXPECT_EQ(adapter.getState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A), 1) << control;
    EXPECT_EQ(adapter.getState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_MASK), 1 << RETRO_DEVICE_ID_JOYPAD_A)
        << control;
  }
}

TEST(CoreInputAdapterTest, AnInvertedEncodingAnswersOneWhenItsControlIsReleased) {
  controls::LayoutRegistry layouts{platforms::controllerTypes()};
  FakeControllerInput input{layouts};
  controls::FixedPortSetupSource ports{setupWith("gb.builtin")};
  RecordingCore core;
  CoreInputAdapter adapter{{.devices = {{.type = {"gb.builtin"},
                                         .retroDevice = RETRO_DEVICE_JOYPAD,
                                         .ports = {0},
                                         .encodings = {{.control = {"a"},
                                                        .part = controls::Part::Value,
                                                        .queryValues = {RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A},
                                                        .inverted = true}}}}},
                           layouts, input, ports};
  input.plugIn(0, "gb.builtin");
  adapter.beginFrame(core);

  EXPECT_EQ(adapter.getState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A), 1);

  input.hold(0, "a", 7);
  adapter.beginFrame(core);

  EXPECT_EQ(adapter.getState(0, RETRO_DEVICE_JOYPAD, 0, RETRO_DEVICE_ID_JOYPAD_A), 0);
}

TEST_F(GambatteAdapterTest, EachControlAnswersItsOwnRetroPadButtonAndNoOther) {
  const std::map<std::string, unsigned> expected = {{"a", RETRO_DEVICE_ID_JOYPAD_A},
                                                    {"b", RETRO_DEVICE_ID_JOYPAD_B},
                                                    {"start", RETRO_DEVICE_ID_JOYPAD_START},
                                                    {"select", RETRO_DEVICE_ID_JOYPAD_SELECT},
                                                    {"dpad_up", RETRO_DEVICE_ID_JOYPAD_UP},
                                                    {"dpad_down", RETRO_DEVICE_ID_JOYPAD_DOWN},
                                                    {"dpad_left", RETRO_DEVICE_ID_JOYPAD_LEFT},
                                                    {"dpad_right", RETRO_DEVICE_ID_JOYPAD_RIGHT}};

  for (const auto &[control, retroId] : expected) {
    m_input.plugIn(0, "gb.builtin");
    m_input.hold(0, control);
    runFrame();

    for (unsigned id = 0; id <= RETRO_DEVICE_ID_JOYPAD_R3; ++id) {
      EXPECT_EQ(joypad(id), id == retroId ? 1 : 0) << control << " asked as RetroPad id " << id;
    }
  }
}

TEST_F(GambatteAdapterTest, AnswersComeFromTheLastPoll) {
  runFrame();
  m_input.hold(0, "a");

  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A), 0);
  runFrame();
  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A), 1);
}

TEST_F(GambatteAdapterTest, ASecondPollInOneFrameIsNotPassedOn) {
  runFrame();
  m_input.hold(0, "a");
  m_adapter.poll();

  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A), 0);
}

TEST_F(GambatteAdapterTest, ACoreThatReadsBeforePollingStillGetsThisFramesInput) {
  m_input.hold(0, "a");
  m_adapter.beginFrame(m_core);

  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A), 1);
}

TEST_F(GambatteAdapterTest, QueriesOutsideTheProfileReadAsNothing) {
  m_input.hold(0, "a");
  runFrame();

  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_X), 0);
  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A, 1), 0);
  EXPECT_EQ(m_adapter.getState(0, RETRO_DEVICE_ANALOG, RETRO_DEVICE_INDEX_ANALOG_LEFT, RETRO_DEVICE_ID_ANALOG_X), 0);
}

TEST_F(GambatteAdapterTest, ASubclassedDeviceIsReadAsItsBaseDevice) {
  m_input.hold(0, "a");
  runFrame();

  const auto subclassed = RETRO_DEVICE_SUBCLASS(RETRO_DEVICE_JOYPAD, 1);
  EXPECT_EQ(m_adapter.getState(0, subclassed, 0, RETRO_DEVICE_ID_JOYPAD_A), 1);
}

TEST_F(GambatteAdapterTest, TheFirstFramePlugsInWhatThePortSetupSays) {
  runFrame();

  EXPECT_EQ(m_core.portDevices.at(0), static_cast<unsigned>(RETRO_DEVICE_JOYPAD));
}

TEST_F(GambatteAdapterTest, AChangedPortSetupIsPluggedInAtTheNextFrame) {
  runFrame();
  m_ports.set({.ports = {{}}});

  runFrame();

  EXPECT_EQ(m_core.portDevices.at(0), static_cast<unsigned>(RETRO_DEVICE_NONE));
}

TEST_F(GambatteAdapterTest, AnUnchangedPortSetupIsNotSentAgain) {
  runFrame();
  const auto calls = m_core.calls;

  runFrame();

  EXPECT_EQ(m_core.calls, calls);
}

TEST_F(GambatteAdapterTest, TheButtonMaskHasABitForEachHeldButton) {
  m_input.hold(0, "a");
  m_input.hold(0, "start");
  runFrame();

  EXPECT_EQ(static_cast<uint16_t>(joypad(RETRO_DEVICE_ID_JOYPAD_MASK)),
            (1u << RETRO_DEVICE_ID_JOYPAD_A) | (1u << RETRO_DEVICE_ID_JOYPAD_START));
}

TEST_F(GambatteAdapterTest, ASecondPortIsLeftUnplugged) {
  const platforms::ControllerTypeId pad{"gb.builtin"};
  m_ports.set({.ports = {{pad}, {pad}}});
  m_input.plugIn(1, "gb.builtin");
  m_input.hold(1, "a");
  runFrame();

  EXPECT_EQ(m_core.portDevices.at(1), static_cast<unsigned>(RETRO_DEVICE_NONE));
  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A, 1), 0);
}

TEST_F(GambatteAdapterTest, AFrameForADifferentPadReadsAsNothing) {
  m_input.plugIn(0, "n64.pad");
  m_input.hold(0, "a");
  runFrame();

  EXPECT_EQ(joypad(RETRO_DEVICE_ID_JOYPAD_A), 0);
}

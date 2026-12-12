#include "test_gamepad.hpp"

#include <firelight/controls/fixed_port_setup_source.hpp>
#include <firelight/controls/layout.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <algorithm>
#include <gtest/gtest.h>

namespace firelight::input {
namespace {

using controls::PortAssignment;
using controls::PortSetup;
using platforms::ControllerTypeId;

const ControllerTypeId N64_PAD{"n64.pad"};
const ControllerTypeId GBA_PAD{"gba.pad"};

PortSetup portsOf(std::initializer_list<std::optional<ControllerTypeId>> types) {
  PortSetup setup;
  for (const auto &type : types) {
    setup.ports.push_back(PortAssignment{type});
  }
  return setup;
}

bool allNeutral(const controls::ControllerFrame &frame) {
  return std::ranges::all_of(frame.values, [](const int16_t v) { return v == 0; });
}

class ControllerInputTest : public testing::Test {
protected:
  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::FixedPortSetupSource m_portSetup{PortSetup{}};
  InputServiceImpl m_service{m_layouts, m_portSetup, m_repo};
};

TEST_F(ControllerInputTest, NoFrameBeforeTheFirstPoll) {
  m_portSetup.set(portsOf({N64_PAD}));

  const auto frame = m_service.getFrame(0);

  EXPECT_EQ(frame.layout, nullptr);
  EXPECT_TRUE(frame.values.empty());
}

TEST_F(ControllerInputTest, NoPortsGiveNoFrames) {
  m_service.poll();

  EXPECT_EQ(m_service.getFrame(0).layout, nullptr);
}

TEST_F(ControllerInputTest, EachPortGetsTheLayoutOfItsControllerType) {
  m_portSetup.set(portsOf({N64_PAD, GBA_PAD}));

  m_service.poll();

  const auto n64 = m_service.getFrame(0);
  ASSERT_NE(n64.layout, nullptr);
  EXPECT_EQ(n64.layout->type(), N64_PAD);
  EXPECT_EQ(n64.values.size(), n64.layout->size());

  const auto gba = m_service.getFrame(1);
  ASSERT_NE(gba.layout, nullptr);
  EXPECT_EQ(gba.layout->type(), GBA_PAD);
  EXPECT_EQ(gba.values.size(), gba.layout->size());
}

TEST_F(ControllerInputTest, AnEmptyPortHasNoLayoutOrValues) {
  m_portSetup.set(portsOf({N64_PAD, std::nullopt, N64_PAD}));

  m_service.poll();

  const auto empty = m_service.getFrame(1);
  EXPECT_EQ(empty.layout, nullptr);
  EXPECT_TRUE(empty.values.empty());
  EXPECT_NE(m_service.getFrame(2).layout, nullptr);
}

TEST_F(ControllerInputTest, AnUnknownControllerTypeHasNoLayoutOrValues) {
  m_portSetup.set(portsOf({ControllerTypeId{"n64.nothing"}}));

  m_service.poll();

  const auto frame = m_service.getFrame(0);
  EXPECT_EQ(frame.layout, nullptr);
  EXPECT_TRUE(frame.values.empty());
}

TEST_F(ControllerInputTest, PortsOutsideTheSetupHaveNoFrame) {
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  EXPECT_EQ(m_service.getFrame(-1).layout, nullptr);
  EXPECT_EQ(m_service.getFrame(1).layout, nullptr);
  EXPECT_TRUE(m_service.getFrame(1).values.empty());
}

TEST_F(ControllerInputTest, APortWithNoDeviceIsNeutral) {
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.poll();

  EXPECT_TRUE(allNeutral(m_service.getFrame(0)));
}

TEST_F(ControllerInputTest, AConnectedPadWithNothingHeldIsNeutral) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_TRUE(allNeutral(frame));
}

TEST_F(ControllerInputTest, HeldInputIsNeutralUntilBindingsExist) {
  m_service.addGamepad(std::make_shared<TestGamepad>(7));
  m_portSetup.set(portsOf({N64_PAD}));

  m_service.setInput(7, SouthFace, 32767);
  m_service.poll();

  const auto frame = m_service.getFrame(0);
  ASSERT_NE(frame.layout, nullptr);
  EXPECT_TRUE(allNeutral(frame));
}

TEST_F(ControllerInputTest, APortSetupChangeAppliesOnTheNextPoll) {
  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  m_portSetup.set(portsOf({GBA_PAD}));
  EXPECT_EQ(m_service.getFrame(0).layout->type(), N64_PAD);

  m_service.poll();
  EXPECT_EQ(m_service.getFrame(0).layout->type(), GBA_PAD);
}

TEST_F(ControllerInputTest, RemovingPortsDropsTheirFrames) {
  m_portSetup.set(portsOf({N64_PAD, N64_PAD}));
  m_service.poll();

  m_portSetup.set(portsOf({N64_PAD}));
  m_service.poll();

  EXPECT_NE(m_service.getFrame(0).layout, nullptr);
  EXPECT_EQ(m_service.getFrame(1).layout, nullptr);
}

} // namespace
} // namespace firelight::input

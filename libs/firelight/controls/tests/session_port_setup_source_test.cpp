#include <firelight/controls/session_port_setup_source.hpp>

#include <gtest/gtest.h>

using namespace firelight::controls;
using firelight::platforms::ControllerTypeId;

namespace {
const ControllerTypeId NES_PAD{"nes.pad"};
const ControllerTypeId ZAPPER{"nes.zapper"};
} // namespace

TEST(SessionPortSetupSourceTest, NothingIsPluggedInOutsideASession) {
  SessionPortSetupSource source;

  source.plugIn(0);

  EXPECT_TRUE(source.getCurrent()->ports.empty());
}

TEST(SessionPortSetupSourceTest, APluggedInPortGetsTheSessionsControllerType) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);

  source.plugIn(0);

  ASSERT_EQ(source.getCurrent()->ports.size(), 1u);
  EXPECT_EQ(source.getCurrent()->ports[0].type, NES_PAD);
}

TEST(SessionPortSetupSourceTest, PortsBeforeAPluggedInOneStayEmpty) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);

  source.plugIn(1);

  ASSERT_EQ(source.getCurrent()->ports.size(), 2u);
  EXPECT_FALSE(source.getCurrent()->ports[0].type.has_value());
  EXPECT_EQ(source.getCurrent()->ports[1].type, NES_PAD);
}

TEST(SessionPortSetupSourceTest, PluggingInAgainKeepsAChosenType) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);
  source.setPortType(1, ZAPPER);

  source.plugIn(1);

  EXPECT_EQ(source.getCurrent()->ports[1].type, ZAPPER);
}

TEST(SessionPortSetupSourceTest, EndingTheSessionUnplugsEverything) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);
  source.plugIn(0);

  source.end();
  source.plugIn(0);

  EXPECT_TRUE(source.getCurrent()->ports.empty());
}

TEST(SessionPortSetupSourceTest, ANewSessionStartsWithNothingPluggedIn) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);
  source.plugIn(0);

  source.begin(ZAPPER);

  EXPECT_TRUE(source.getCurrent()->ports.empty());
}

TEST(SessionPortSetupSourceTest, ASetupAlreadyHandedOutDoesNotChange) {
  SessionPortSetupSource source;
  source.begin(NES_PAD);
  source.plugIn(0);
  const auto before = source.getCurrent();

  source.plugIn(1);
  source.setPortType(0, ZAPPER);

  ASSERT_EQ(before->ports.size(), 1u);
  EXPECT_EQ(before->ports[0].type, NES_PAD);
}

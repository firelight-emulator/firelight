#include <firelight/controls/fixed_port_setup_source.hpp>

#include <gtest/gtest.h>

using namespace firelight::controls;
using firelight::platforms::ControllerTypeId;

TEST(FixedPortSetupSourceTest, ReturnsTheSetupItWasGiven) {
  const FixedPortSetupSource source(PortSetup{{PortAssignment{ControllerTypeId{"n64.pad"}}, PortAssignment{}}});

  const auto setup = source.getCurrent();

  ASSERT_NE(setup, nullptr);
  ASSERT_EQ(setup->ports.size(), 2u);
  EXPECT_EQ(setup->ports[0].type, ControllerTypeId{"n64.pad"});
  EXPECT_FALSE(setup->ports[1].type.has_value());
}

TEST(FixedPortSetupSourceTest, SetReplacesTheCurrentSetup) {
  FixedPortSetupSource source(PortSetup{});

  source.set(PortSetup{{PortAssignment{ControllerTypeId{"gba.pad"}}}});

  ASSERT_EQ(source.getCurrent()->ports.size(), 1u);
  EXPECT_EQ(source.getCurrent()->ports[0].type, ControllerTypeId{"gba.pad"});
}

TEST(FixedPortSetupSourceTest, ASetupAlreadyHandedOutDoesNotChange) {
  FixedPortSetupSource source(PortSetup{{PortAssignment{ControllerTypeId{"n64.pad"}}}});
  const auto before = source.getCurrent();

  source.set(PortSetup{});

  ASSERT_EQ(before->ports.size(), 1u);
  EXPECT_EQ(before->ports[0].type, ControllerTypeId{"n64.pad"});
  EXPECT_TRUE(source.getCurrent()->ports.empty());
}

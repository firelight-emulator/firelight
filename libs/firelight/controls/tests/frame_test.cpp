#include <firelight/controls/frame.hpp>
#include <firelight/controls/port_setup.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>
#include <vector>

using namespace firelight::controls;
using firelight::platforms::ControlId;
using firelight::platforms::ControllerTypeId;

namespace {

// N64 pad on port 0 with values set by the test
class FakeControllerInput final : public IControllerInput {
public:
  explicit FakeControllerInput(const ControllerLayout &layout)
      : m_layout(layout), m_pending(layout.size()), m_polled(layout.size()) {}

  void hold(const ControlId &control, const int16_t value, const Part part = Part::Value) {
    m_pending[m_layout.indexOf(control, part).value()] = value;
  }

  void poll() override { m_polled = m_pending; }

  [[nodiscard]] ControllerFrame getFrame(const int port) const override {
    if (port != 0) {
      return {};
    }
    return {&m_layout, m_polled};
  }

private:
  const ControllerLayout &m_layout;
  std::vector<int16_t> m_pending;
  std::vector<int16_t> m_polled;
};

int16_t read(const ControllerFrame &frame, const char *control, const Part part = Part::Value) {
  return frame.values[frame.layout->indexOf(ControlId{control}, part).value()];
}

} // namespace

TEST(ControllerFrameTest, ADefaultFrameHasNothingPluggedIn) {
  constexpr ControllerFrame frame;

  EXPECT_EQ(frame.layout, nullptr);
  EXPECT_TRUE(frame.values.empty());
}

TEST(ControllerFrameTest, ACallerReadsAPortsValuesThroughItsLayout) {
  const LayoutRegistry layouts(firelight::platforms::controllerTypes());
  const auto *n64 = layouts.find(ControllerTypeId{"n64.pad"});
  ASSERT_NE(n64, nullptr);
  FakeControllerInput input(*n64);

  input.hold({"a"}, 1);
  input.hold({"c_down"}, 1);
  input.hold({"stick"}, 32767, Part::X);
  input.poll();

  const auto frame = input.getFrame(0);
  ASSERT_EQ(frame.values.size(), n64->size());
  EXPECT_EQ(read(frame, "a"), 1);
  EXPECT_EQ(read(frame, "b"), 0);
  EXPECT_EQ(read(frame, "c_down"), 1);
  EXPECT_EQ(read(frame, "stick", Part::X), 32767);
  EXPECT_EQ(read(frame, "stick", Part::Y), 0);
  EXPECT_EQ(input.getFrame(1).layout, nullptr);
}

TEST(PortSetupTest, PortAssignmentsCompareByWhatIsPluggedIn) {
  const PortAssignment pad{ControllerTypeId{"nes.pad"}};
  const PortAssignment zapper{ControllerTypeId{"nes.zapper"}};

  EXPECT_EQ(pad, (PortAssignment{ControllerTypeId{"nes.pad"}}));
  EXPECT_NE(pad, zapper);
  EXPECT_NE(pad, PortAssignment{});
}

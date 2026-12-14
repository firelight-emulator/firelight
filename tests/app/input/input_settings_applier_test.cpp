#include "../../../libs/firelight/input/tests/test_gamepad.hpp"

#include <firelight/controls/layout.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>
#include <firelight/settings/settings_service.hpp>
#include <firelight/settings/sqlite_settings_repository.hpp>

#include <gtest/gtest.h>
#include <input/input_settings_applier.hpp>

namespace firelight::input {
namespace {

constexpr auto KEY = "prioritize-controller-over-keyboard";

class InputSettingsApplierTest : public testing::Test {
protected:
  SqliteControllerRepository m_repo{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::SessionPortSetupSource m_ports;
  InputServiceImpl m_input{m_layouts, m_ports, m_repo};

  settings::SqliteSettingsRepository m_settingsRepo{":memory:"};
  settings::SettingsService m_settings{m_settingsRepo};
};

TEST_F(InputSettingsApplierTest, TheStoredValueIsAppliedAtOnce) {
  ASSERT_TRUE(m_settings.setGlobalValue(KEY, "false"));

  const InputSettingsApplier applier(m_input, m_settings);

  EXPECT_FALSE(m_input.preferGamepadOverKeyboard());
}

TEST_F(InputSettingsApplierTest, AChangeIsApplied) {
  const InputSettingsApplier applier(m_input, m_settings);

  ASSERT_TRUE(m_settings.setGlobalValue(KEY, "false"));

  EXPECT_FALSE(m_input.preferGamepadOverKeyboard());
}

TEST_F(InputSettingsApplierTest, AResetGoesBackToTheDefault) {
  ASSERT_TRUE(m_settings.setGlobalValue(KEY, "false"));
  const InputSettingsApplier applier(m_input, m_settings);

  ASSERT_TRUE(m_settings.resetGlobalValue(KEY));

  EXPECT_TRUE(m_input.preferGamepadOverKeyboard());
}

TEST_F(InputSettingsApplierTest, NothingIsAppliedOnceItsGone) {
  {
    const InputSettingsApplier applier(m_input, m_settings);
  }

  ASSERT_TRUE(m_settings.setGlobalValue(KEY, "false"));

  EXPECT_TRUE(m_input.preferGamepadOverKeyboard());
}

} // namespace
} // namespace firelight::input

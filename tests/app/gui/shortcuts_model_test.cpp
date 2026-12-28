#include "gui/shortcuts_model.hpp"

#include "service_accessor.hpp"

#include <firelight/controls/layout.hpp>
#include <firelight/controls/session_port_setup_source.hpp>
#include <firelight/input/input_service_impl.hpp>
#include <firelight/input/shortcut_registry.hpp>
#include <firelight/input/sqlite_controller_repository.hpp>
#include <firelight/platforms/platform_catalog.hpp>

#include <gtest/gtest.h>

namespace firelight::gui {

class ShortcutsModelTest : public testing::Test, public ServiceAccessor {
protected:
  input::SqliteControllerRepository m_repository{":memory:"};
  controls::LayoutRegistry m_layouts{platforms::controllerTypes()};
  controls::SessionPortSetupSource m_ports;
  input::InputServiceImpl m_inputService{m_layouts, m_ports, m_repository};
  input::InputService *m_previousInputService = nullptr;
  int m_profileCount = 0;

  void SetUp() override {
    input::ShortcutRegistry::instance().loadFromString(R"({
      "actions": [
        {"id": "fast_forward", "label": "Fast forward", "category": "Speed",
         "activation": "hold", "scope": "in-game"},
        {"id": "save_state", "label": "Create suspend point", "category": "Suspend Points",
         "activation": "press", "scope": "in-game"},
        {"id": "screenshot", "label": "Screenshot", "category": "System",
         "activation": "press", "scope": "always"},
        {"id": "mute", "label": "Mute", "category": "System",
         "activation": "press", "scope": "always", "disabled": true}
      ],
      "defaults": {
        "gamepad": {"fast_forward": ["Select+RightTrigger"],
                    "screenshot": ["Select+DpadUp"]},
        "keyboard": {"save_state": ["F1"]}
      }
    })");
    m_previousInputService = getInputService();
    setInputService(&m_inputService);
  }

  void TearDown() override {
    setInputService(m_previousInputService);
    input::ShortcutRegistry::instance().clear();
  }

  std::unique_ptr<ShortcutsModel> makeModel(const DeviceType device = DeviceType::Gamepad) {
    auto model = std::make_unique<ShortcutsModel>();
    model->setProfileId(m_repository.createProfile("Profile " + std::to_string(++m_profileCount), device)->getId());
    return model;
  }

  static QVariant valueAt(const ShortcutsModel &model, const QString &id, const char *role) {
    const auto roles = model.roleNames();
    int wanted = -1;
    for (auto it = roles.begin(); it != roles.end(); ++it) {
      if (it.value() == role) {
        wanted = it.key();
      }
    }
    for (int row = 0; row < model.rowCount({}); ++row) {
      const auto index = model.index(row);
      if (model.data(index, roles.key("shortcutId")).toString() == id) {
        return model.data(index, wanted);
      }
    }
    return {};
  }
};

TEST_F(ShortcutsModelTest, DefaultRowsReadUnmodified) {
  const auto model = makeModel();
  EXPECT_FALSE(valueAt(*model, "fast_forward", "isModified").toBool());
  EXPECT_FALSE(valueAt(*model, "screenshot", "isModified").toBool());
  EXPECT_FALSE(valueAt(*model, "save_state", "isModified").toBool());
}

TEST_F(ShortcutsModelTest, RebindingMarksTheRowModified) {
  const auto model = makeModel();
  model->addBinding("fast_forward", {}, static_cast<int>(input::GamepadInput::SouthFace));

  EXPECT_TRUE(valueAt(*model, "fast_forward", "isModified").toBool());
  EXPECT_FALSE(valueAt(*model, "screenshot", "isModified").toBool());
}

TEST_F(ShortcutsModelTest, ClearingADefaultMarksTheRowModified) {
  const auto model = makeModel();
  model->clearBindings("fast_forward");

  EXPECT_FALSE(valueAt(*model, "fast_forward", "hasBinding").toBool());
  EXPECT_TRUE(valueAt(*model, "fast_forward", "isModified").toBool());
}

TEST_F(ShortcutsModelTest, ResetToDefaultRestoresTheBinding) {
  const auto model = makeModel();
  model->addBinding("fast_forward", {}, static_cast<int>(input::GamepadInput::SouthFace));
  ASSERT_TRUE(valueAt(*model, "fast_forward", "isModified").toBool());

  model->resetToDefault("fast_forward");

  EXPECT_FALSE(valueAt(*model, "fast_forward", "isModified").toBool());
  EXPECT_EQ(
      m_inputService.getBindings(model->getProfileId(), input::ANY_CONTROLLER, input::shortcutTarget("fast_forward")),
      std::vector<input::Binding>{{.source = *input::parseInputSource("Select+RightTrigger", DeviceType::Gamepad)}});
}

TEST_F(ShortcutsModelTest, ResetOnARowWithNoDefaultUnbindsIt) {
  const auto model = makeModel();
  model->addBinding("save_state", {}, static_cast<int>(input::GamepadInput::NorthFace));
  ASSERT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());

  model->resetToDefault("save_state");

  EXPECT_FALSE(valueAt(*model, "save_state", "hasBinding").toBool());
  EXPECT_FALSE(valueAt(*model, "save_state", "isModified").toBool());
}

TEST_F(ShortcutsModelTest, KeyboardProfileReadsTheKeyboardDefaults) {
  const auto model = makeModel(DeviceType::Keyboard);

  EXPECT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());
  EXPECT_FALSE(valueAt(*model, "fast_forward", "hasBinding").toBool());
}

TEST_F(ShortcutsModelTest, DisabledActionsAreLeftOut) {
  const auto model = makeModel();

  EXPECT_EQ(model->rowCount({}), 3);
  EXPECT_FALSE(valueAt(*model, "mute", "name").isValid());
}

TEST_F(ShortcutsModelTest, AComboIsLabeledWithItsModifiersFirst) {
  const auto pad = makeModel();
  pad->clearBindings("save_state");
  pad->addBinding("save_state", {input::Select}, input::RightTrigger);
  EXPECT_EQ(valueAt(*pad, "save_state", "bindingsLabel").toString(),
            QString("%1 + %2").arg(input::displayName(input::Select), input::displayName(input::RightTrigger)));

  const auto keys = makeModel(DeviceType::Keyboard);
  keys->clearBindings("save_state");
  keys->addBinding("save_state", {static_cast<int>(input::Key::LeftShift)}, static_cast<int>(input::Key::F5));
  EXPECT_EQ(valueAt(*keys, "save_state", "bindingsLabel").toString().toStdString(),
            input::keyLabel(input::Key::LeftShift) + " + " + input::keyLabel(input::Key::F5));
}

TEST_F(ShortcutsModelTest, ChangesAreStoredWithTheProfile) {
  const auto model = makeModel();
  model->addBinding("save_state", {}, input::NorthFace);

  ShortcutsModel other;
  EXPECT_FALSE(valueAt(other, "save_state", "hasBinding").toBool());

  other.setProfileId(model->getProfileId());
  EXPECT_TRUE(valueAt(other, "save_state", "hasBinding").toBool());

  other.setProfileId(-1);
  EXPECT_FALSE(valueAt(other, "fast_forward", "hasBinding").toBool());
}

TEST_F(ShortcutsModelTest, AControllerTypeStartsFromTheSharedShortcuts) {
  const auto model = makeModel();
  model->clearBindings("save_state");
  model->addBinding("save_state", {}, input::NorthFace);

  model->setControllerType("n64.pad");
  EXPECT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());
  EXPECT_FALSE(valueAt(*model, "save_state", "isModified").toBool());

  model->clearBindings("save_state");
  EXPECT_FALSE(valueAt(*model, "save_state", "hasBinding").toBool());

  model->setControllerType("snes.pad");
  EXPECT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());

  model->setControllerType("n64.pad");
  model->resetToDefault("save_state");
  EXPECT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());
}

TEST_F(ShortcutsModelTest, AProfileStartsFromTheGlobalShortcuts) {
  ShortcutsModel global;
  global.setProfileId(m_inputService.getGlobalShortcutsProfileId(DeviceType::Gamepad));
  EXPECT_FALSE(valueAt(global, "save_state", "isModified").toBool());
  global.addBinding("save_state", {}, input::NorthFace);
  EXPECT_TRUE(valueAt(global, "save_state", "isModified").toBool());

  const auto model = makeModel();
  EXPECT_TRUE(valueAt(*model, "save_state", "hasBinding").toBool());
  EXPECT_FALSE(valueAt(*model, "save_state", "isModified").toBool());

  global.resetToDefault("save_state");
  EXPECT_FALSE(valueAt(global, "save_state", "hasBinding").toBool());
}

} // namespace firelight::gui

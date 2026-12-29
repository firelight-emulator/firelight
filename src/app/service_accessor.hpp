#pragma once

namespace firelight::gui {
class GameImageProvider;
}

namespace firelight {
namespace saves {
class ISaveManager;
}

namespace library {
class IUserLibrary;
}
namespace achievements {
class IAchievementService;
}
namespace settings {
class SettingsService;
}
namespace emulation {
class ShortcutActions;
}
namespace input {
class InputService;
}
namespace controls {
class IControllerFeedback;
class IControllerInput;
class IPortSetupSource;
class LayoutRegistry;
}

class ServiceAccessor {
public:
  static void setGameImageProvider(gui::GameImageProvider *provider);
  static void setSaveManager(saves::ISaveManager *manager);
  static void setInputService(input::InputService *service);
  static void setControllerFeedback(controls::IControllerFeedback *feedback);
  static void setControllerInput(controls::IControllerInput *input);
  static void setPortSetupSource(controls::IPortSetupSource *ports);
  static void setLayoutRegistry(const controls::LayoutRegistry *layouts);
  static void setSettingsService(settings::SettingsService *service);
  static void setAchievementService(achievements::IAchievementService *service);
  static void setLibraryService(library::IUserLibrary *service);
  static void setShortcutActions(emulation::ShortcutActions *actions);

protected:
  static gui::GameImageProvider *getGameImageProvider();
  static saves::ISaveManager *getSaveManager();
  static input::InputService *getInputService();
  static controls::IControllerFeedback *getControllerFeedback();
  static controls::IControllerInput *getControllerInput();
  static controls::IPortSetupSource *getPortSetupSource();
  static const controls::LayoutRegistry *getLayoutRegistry();
  static settings::SettingsService *getSettingsService();
  static achievements::IAchievementService *getAchievementService();
  static library::IUserLibrary *getLibraryService();
  static emulation::ShortcutActions *getShortcutActions();

private:
  static gui::GameImageProvider *s_gameImageProvider;
  static saves::ISaveManager *s_saveManager;
  static input::InputService *s_inputService;
  static controls::IControllerFeedback *s_controllerFeedback;
  static controls::IControllerInput *s_controllerInput;
  static controls::IPortSetupSource *s_portSetupSource;
  static const controls::LayoutRegistry *s_layoutRegistry;
  static settings::SettingsService *s_settingsService;
  static achievements::IAchievementService *s_achievementService;
  static library::IUserLibrary *s_libraryService;
  static emulation::ShortcutActions *s_shortcutActions;
};

} // namespace firelight

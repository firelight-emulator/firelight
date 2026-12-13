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
class AchievementService;
}
namespace settings {
class SettingsService;
}
namespace input {
class InputService;
}
namespace controls {
class IControllerFeedback;
}

class ServiceAccessor {
public:
  static void setGameImageProvider(gui::GameImageProvider *provider);
  static void setSaveManager(saves::ISaveManager *manager);
  static void setInputService(input::InputService *service);
  static void setControllerFeedback(controls::IControllerFeedback *feedback);
  static void setSettingsService(settings::SettingsService *service);
  static void setAchievementService(achievements::AchievementService *service);
  static void setLibraryService(library::IUserLibrary *service);

protected:
  static gui::GameImageProvider *getGameImageProvider();
  static saves::ISaveManager *getSaveManager();
  static input::InputService *getInputService();
  static controls::IControllerFeedback *getControllerFeedback();
  static settings::SettingsService *getSettingsService();
  static achievements::AchievementService *getAchievementService();
  static library::IUserLibrary *getLibraryService();

private:
  static gui::GameImageProvider *s_gameImageProvider;
  static saves::ISaveManager *s_saveManager;
  static input::InputService *s_inputService;
  static controls::IControllerFeedback *s_controllerFeedback;
  static settings::SettingsService *s_settingsService;
  static achievements::AchievementService *s_achievementService;
  static library::IUserLibrary *s_libraryService;
};

} // namespace firelight

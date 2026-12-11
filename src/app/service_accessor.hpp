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
class IControllerRepository;
class InputService;
}

class ServiceAccessor {
public:
  static void setGamepadProfileRepository(input::IControllerRepository *repository);
  static void setGameImageProvider(gui::GameImageProvider *provider);
  static void setSaveManager(saves::ISaveManager *manager);
  static void setInputService(input::InputService *service);
  static void setSettingsService(settings::SettingsService *service);
  static void setAchievementService(achievements::AchievementService *service);
  static void setLibraryService(library::IUserLibrary *service);

protected:
  static input::IControllerRepository *getGamepadProfileRepository();
  static gui::GameImageProvider *getGameImageProvider();
  static saves::ISaveManager *getSaveManager();
  static input::InputService *getInputService();
  static settings::SettingsService *getSettingsService();
  static achievements::AchievementService *getAchievementService();
  static library::IUserLibrary *getLibraryService();

private:
  static input::IControllerRepository *s_gamepadProfileRepository;
  static gui::GameImageProvider *s_gameImageProvider;
  static saves::ISaveManager *s_saveManager;
  static input::InputService *s_inputService;
  static settings::SettingsService *s_settingsService;
  static achievements::AchievementService *s_achievementService;
  static library::IUserLibrary *s_libraryService;
};

} // namespace firelight

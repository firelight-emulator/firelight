#pragma once

namespace firelight {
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

class ServiceAccessor {
public:
  static void setInputService(input::InputService *service);
  static void setSettingsService(settings::SettingsService *service);
  static void setAchievementService(achievements::AchievementService *service);
  static void setLibraryService(library::IUserLibrary *service);

protected:
  static input::InputService *getInputService();
  static settings::SettingsService *getSettingsService();
  static achievements::AchievementService *getAchievementService();
  static library::IUserLibrary *getLibraryService();

private:
  static input::InputService *s_inputService;
  static settings::SettingsService *s_settingsService;
  static achievements::AchievementService *s_achievementService;
  static library::IUserLibrary *s_libraryService;
};

} // namespace firelight

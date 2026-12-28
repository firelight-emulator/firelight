#include "service_accessor.hpp"

namespace firelight {

gui::GameImageProvider *ServiceAccessor::s_gameImageProvider;
saves::ISaveManager *ServiceAccessor::s_saveManager;
input::InputService *ServiceAccessor::s_inputService;
controls::IControllerFeedback *ServiceAccessor::s_controllerFeedback;
controls::IControllerInput *ServiceAccessor::s_controllerInput;
controls::IPortSetupSource *ServiceAccessor::s_portSetupSource;
const controls::LayoutRegistry *ServiceAccessor::s_layoutRegistry;
settings::SettingsService *ServiceAccessor::s_settingsService;
achievements::IAchievementService *ServiceAccessor::s_achievementService;
library::IUserLibrary *ServiceAccessor::s_libraryService;
emulation::ShortcutActions *ServiceAccessor::s_shortcutActions;

void ServiceAccessor::setGameImageProvider(gui::GameImageProvider *provider) {
  s_gameImageProvider = provider;
}

void ServiceAccessor::setSaveManager(saves::ISaveManager *manager) {
  s_saveManager = manager;
}

void ServiceAccessor::setInputService(input::InputService *service) {
  s_inputService = service;
}
void ServiceAccessor::setControllerFeedback(controls::IControllerFeedback *feedback) { s_controllerFeedback = feedback; }
void ServiceAccessor::setControllerInput(controls::IControllerInput *input) { s_controllerInput = input; }
void ServiceAccessor::setPortSetupSource(controls::IPortSetupSource *ports) { s_portSetupSource = ports; }
void ServiceAccessor::setLayoutRegistry(const controls::LayoutRegistry *layouts) { s_layoutRegistry = layouts; }
void ServiceAccessor::setSettingsService(settings::SettingsService *service) {
  s_settingsService = service;
}
void ServiceAccessor::setAchievementService(
    achievements::IAchievementService *service) {
  s_achievementService = service;
}
void ServiceAccessor::setLibraryService(library::IUserLibrary *service) { s_libraryService = service; }
void ServiceAccessor::setShortcutActions(emulation::ShortcutActions *actions) { s_shortcutActions = actions; }

gui::GameImageProvider *ServiceAccessor::getGameImageProvider() {
  return s_gameImageProvider;
}

saves::ISaveManager *ServiceAccessor::getSaveManager() {
  return s_saveManager;
}

input::InputService *ServiceAccessor::getInputService() {
  return s_inputService;
}
controls::IControllerFeedback *ServiceAccessor::getControllerFeedback() { return s_controllerFeedback; }
controls::IControllerInput *ServiceAccessor::getControllerInput() { return s_controllerInput; }
controls::IPortSetupSource *ServiceAccessor::getPortSetupSource() { return s_portSetupSource; }
const controls::LayoutRegistry *ServiceAccessor::getLayoutRegistry() { return s_layoutRegistry; }
settings::SettingsService *ServiceAccessor::getSettingsService() {
  return s_settingsService;
}
achievements::IAchievementService *ServiceAccessor::getAchievementService() {
  return s_achievementService;
}
library::IUserLibrary *ServiceAccessor::getLibraryService() {
  return s_libraryService;
}
emulation::ShortcutActions *ServiceAccessor::getShortcutActions() { return s_shortcutActions; }
} // namespace firelight
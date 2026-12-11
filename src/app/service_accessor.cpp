#include "service_accessor.hpp"

namespace firelight {

input::IControllerRepository *ServiceAccessor::s_gamepadProfileRepository;
gui::GameImageProvider *ServiceAccessor::s_gameImageProvider;
saves::ISaveManager *ServiceAccessor::s_saveManager;
input::InputService *ServiceAccessor::s_inputService;
settings::SettingsService *ServiceAccessor::s_settingsService;
achievements::AchievementService *ServiceAccessor::s_achievementService;
library::IUserLibrary *ServiceAccessor::s_libraryService;

void ServiceAccessor::setGamepadProfileRepository(input::IControllerRepository *repository) {
  s_gamepadProfileRepository = repository;
}

void ServiceAccessor::setGameImageProvider(gui::GameImageProvider *provider) {
  s_gameImageProvider = provider;
}

void ServiceAccessor::setSaveManager(saves::ISaveManager *manager) {
  s_saveManager = manager;
}

void ServiceAccessor::setInputService(input::InputService *service) {
  s_inputService = service;
}
void ServiceAccessor::setSettingsService(settings::SettingsService *service) {
  s_settingsService = service;
}
void ServiceAccessor::setAchievementService(
    achievements::AchievementService *service) {
  s_achievementService = service;
}
void ServiceAccessor::setLibraryService(library::IUserLibrary *service) { s_libraryService = service; }

input::IControllerRepository *ServiceAccessor::getGamepadProfileRepository() {
  return s_gamepadProfileRepository;
}

gui::GameImageProvider *ServiceAccessor::getGameImageProvider() {
  return s_gameImageProvider;
}

saves::ISaveManager *ServiceAccessor::getSaveManager() {
  return s_saveManager;
}

input::InputService *ServiceAccessor::getInputService() {
  return s_inputService;
}
settings::SettingsService *ServiceAccessor::getSettingsService() {
  return s_settingsService;
}
achievements::AchievementService *ServiceAccessor::getAchievementService() {
  return s_achievementService;
}
library::IUserLibrary *ServiceAccessor::getLibraryService() {
  return s_libraryService;
}
} // namespace firelight
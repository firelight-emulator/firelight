#include "qt_credential_store.hpp"

namespace firelight::achievements {
std::optional<Credentials> QtCredentialStore::loadCredentials() const {
  QSettings settings;
  settings.beginGroup("RetroAchievements");

  const auto username = settings.value("Username", "").toString();
  const auto token = settings.value("ConnectToken", "").toString();

  if (username.isEmpty() || token.isEmpty()) {
    return std::nullopt;
  }

  return Credentials{.username = username.toStdString(), .token = token.toStdString()};
}

void QtCredentialStore::saveCredentials(const Credentials &credentials) {
  QSettings settings;
  settings.beginGroup("RetroAchievements");

  settings.setValue("Username", QString::fromStdString(credentials.username));
  settings.setValue("ConnectToken", QString::fromStdString(credentials.token));
}

void QtCredentialStore::clearCredentials() {
  QSettings settings;
  settings.beginGroup("RetroAchievements");

  settings.remove("Username");
  settings.remove("ConnectToken");
}
} // namespace firelight::achievements
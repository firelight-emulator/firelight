#pragma once

#include <app/emulation/launch_options.hpp>

#include <QObject>
#include <QString>

namespace firelight::cli {

class StartupOptions : public QObject {
  Q_OBJECT
  Q_PROPERTY(bool exitOnClose READ exitOnClose CONSTANT)

  /// -1 = unset (use the saved preference), 0 = windowed, 1 = fullscreen
  Q_PROPERTY(int fullscreenOverride READ fullscreenOverride CONSTANT)
  /// The route to open instead of the default, or empty for the default
  Q_PROPERTY(QString startupRoute READ startupRoute CONSTANT)
  /// The game to launch on startup, or empty for none
  Q_PROPERTY(QString romPath READ romPath CONSTANT)
  Q_PROPERTY(firelight::emulation::LaunchOptions launchOptions READ launchOptions CONSTANT)

public:
  struct Data {
    int fullscreenOverride = -1;
    QString startupRoute;
    bool exitOnClose = false;
    QString romPath;
    emulation::LaunchOptions launchOptions;
  };

  explicit StartupOptions(Data data, QObject *parent = nullptr) : QObject(parent), m_data(std::move(data)) {}

  [[nodiscard]] int fullscreenOverride() const { return m_data.fullscreenOverride; }

  [[nodiscard]] QString startupRoute() const { return m_data.startupRoute; }

  [[nodiscard]] bool exitOnClose() const { return m_data.exitOnClose; }

  [[nodiscard]] QString romPath() const { return m_data.romPath; }

  [[nodiscard]] emulation::LaunchOptions launchOptions() const { return m_data.launchOptions; }

private:
  Data m_data;
};

} // namespace firelight::cli

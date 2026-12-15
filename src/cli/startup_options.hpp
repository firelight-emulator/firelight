#pragma once

#include <QObject>
#include <QString>

namespace firelight::cli {

class StartupOptions : public QObject {
  Q_OBJECT
  /// -1 = unset (use the saved preference), 0 = windowed, 1 = fullscreen
  Q_PROPERTY(int fullscreenOverride READ fullscreenOverride CONSTANT)
  /// The route to open instead of the default, or empty for the default
  Q_PROPERTY(QString startupRoute READ startupRoute CONSTANT)

public:
  struct Data {
    int fullscreenOverride = -1;
    QString startupRoute;
  };

  explicit StartupOptions(Data data, QObject *parent = nullptr) : QObject(parent), m_data(std::move(data)) {}

  [[nodiscard]] int fullscreenOverride() const { return m_data.fullscreenOverride; }

  [[nodiscard]] QString startupRoute() const { return m_data.startupRoute; }

private:
  Data m_data;
};

} // namespace firelight::cli

#pragma once

#include "audio/ui_sound_player.hpp"

#include <QApplication>
#include <QEvent>

namespace firelight {

/// Lets us make it so UI sounds can happen only in response to user inputs when necessary
class FirelightApplication final : public QApplication {
public:
  FirelightApplication(int &argc, char **argv) : QApplication(argc, argv) {}

  void setSoundPlayer(audio::UiSoundPlayer *soundPlayer) { m_soundPlayer = soundPlayer; }

  bool notify(QObject *receiver, QEvent *event) override {
    if (m_soundPlayer == nullptr || !isUserInput(event)) {
      return QApplication::notify(receiver, event);
    }

    audio::UiSoundPlayer::GuiInputScope scope(m_soundPlayer);

    return QApplication::notify(receiver, event);
  }

private:
  static bool isUserInput(const QEvent *event) {
    switch (event->type()) {
    case QEvent::KeyPress:
    case QEvent::MouseButtonPress:
    case QEvent::MouseButtonRelease:
    case QEvent::Wheel:
      return true;
    default:
      return false;
    }
  }

  audio::UiSoundPlayer *m_soundPlayer = nullptr;
};

} // namespace firelight

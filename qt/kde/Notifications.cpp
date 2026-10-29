#include "KdeHooks.h"

#include "MainMenu.h"

#include <KNotification>

#include <QStandardPaths>

namespace qhosttykde {

namespace {

const char* eventId(NotificationEvent event) {
  switch (event) {
    case NotificationEvent::Bell:
      return "Bell";
    case NotificationEvent::CommandFinished:
      return "CommandFinished";
    case NotificationEvent::TerminalMessage:
      return "TerminalMessage";
    case NotificationEvent::Activity:
      return "Activity";
    case NotificationEvent::Silence:
      return "Silence";
  }
  return "TerminalMessage";
}

}  // namespace

bool notify(NotificationEvent event, const QString& title, const QString& body) {
  // KNotification drops events its notifyrc does not declare, so without the
  // installed file nothing would be shown. The frontend's own notification
  // and beep stand in until it is installed.
  if (QStandardPaths::locate(QStandardPaths::GenericDataLocation,
                             QStringLiteral("knotifications6/qhostty.notifyrc"))
          .isEmpty()) {
    return false;
  }
  ensureAboutData();
  // The events are declared in qhostty.notifyrc, which is what puts them on
  // Plasma's notification settings page.
  auto* notification = new KNotification(QString::fromLatin1(eventId(event)));
  notification->setComponentName(QStringLiteral("qhostty"));
  notification->setTitle(title);
  notification->setText(body);
  notification->setHint(QStringLiteral("desktop-entry"),
                        QStringLiteral("io.github.angristan.qhostty"));
  notification->sendEvent();
  return true;
}

}  // namespace qhosttykde

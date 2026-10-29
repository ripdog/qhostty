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
                             QStringLiteral("knotifications6/obake.notifyrc"))
          .isEmpty()) {
    return false;
  }
  ensureAboutData();
  // The events are declared in obake.notifyrc, which is what puts them on
  // Plasma's notification settings page.
  auto* notification = new KNotification(QString::fromLatin1(eventId(event)));
  notification->setComponentName(QStringLiteral("obake"));
  notification->setTitle(title);
  notification->setText(body);
  notification->setHint(QStringLiteral("desktop-entry"),
                        QStringLiteral("io.github.ripdog.obake"));
  notification->sendEvent();
  return true;
}

}  // namespace qhosttykde

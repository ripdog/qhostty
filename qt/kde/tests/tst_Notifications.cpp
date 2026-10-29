#include "KdeHooks.h"

#include <KConfig>
#include <KConfigGroup>

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class NotificationsTest : public QObject {
  Q_OBJECT

 private slots:
  void everyEventIsDeclaredForPlasmasSettingsPage();
  void notifyHandlesEveryEventOnceInstalled();
  void notifyDefersToTheFrontendUntilInstalled();
};

void NotificationsTest::everyEventIsDeclaredForPlasmasSettingsPage() {
  KConfig rc(QStringLiteral(QHOSTTY_NOTIFYRC), KConfig::SimpleConfig);
  const KConfigGroup global = rc.group(QStringLiteral("Global"));
  QCOMPARE(global.readEntry("DesktopEntry"),
           QStringLiteral("io.github.angristan.qhostty"));
  QVERIFY(!global.readEntry("IconName").isEmpty());

  // The ids the frontend raises, and what each does by default.
  const QList<QPair<QString, QString>> events = {
      {QStringLiteral("Bell"), QStringLiteral("Sound")},
      {QStringLiteral("CommandFinished"), QStringLiteral("Popup")},
      {QStringLiteral("TerminalMessage"), QStringLiteral("Popup")},
      {QStringLiteral("Activity"), QStringLiteral("Popup")},
      {QStringLiteral("Silence"), QStringLiteral("Popup")},
  };
  for (const auto& [id, action] : events) {
    const KConfigGroup event = rc.group(QStringLiteral("Event/") + id);
    QVERIFY2(!event.readEntry("Name").isEmpty(), qPrintable(id));
    QVERIFY2(!event.readEntry("Comment").isEmpty(), qPrintable(id));
    QCOMPARE(event.readEntry("Action"), action);
  }
  QCOMPARE(rc.groupList().size(), 1 + events.size());
}

void NotificationsTest::notifyDefersToTheFrontendUntilInstalled() {
  QTemporaryDir data;
  qputenv("XDG_DATA_HOME", data.path().toUtf8());
  qputenv("XDG_DATA_DIRS", data.path().toUtf8());
  QVERIFY(!qhosttykde::notify(qhosttykde::NotificationEvent::Bell,
                              QStringLiteral("title"), QString()));
}

void NotificationsTest::notifyHandlesEveryEventOnceInstalled() {
  using qhosttykde::NotificationEvent;
  QTemporaryDir data;
  QVERIFY(QDir(data.path()).mkpath(QStringLiteral("knotifications6")));
  QVERIFY(QFile::copy(QStringLiteral(QHOSTTY_NOTIFYRC),
                      data.filePath(QStringLiteral(
                          "knotifications6/qhostty.notifyrc"))));
  qputenv("XDG_DATA_HOME", data.path().toUtf8());
  for (const NotificationEvent event :
       {NotificationEvent::Bell, NotificationEvent::CommandFinished,
        NotificationEvent::TerminalMessage, NotificationEvent::Activity,
        NotificationEvent::Silence}) {
    QVERIFY(qhosttykde::notify(event, QStringLiteral("title"),
                               QStringLiteral("body")));
  }
  // Notifications are sent from the event loop.
  QTest::qWait(300);
}

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  NotificationsTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_Notifications.moc"

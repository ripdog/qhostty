#include "KdeHooks.h"

#include <KStatusNotifierItem>

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QtTest>

class TrayIconTest : public QObject {
  Q_OBJECT

 private slots:
  void clickTogglesTheDropDownAndMenuHasTheBasics();
};

void TrayIconTest::clickTogglesTheDropDownAndMenuHasTheBasics() {
  QStringList bindings;
  int windows = 0;
  qhosttykde::installTrayIcon(
      {[]() { return ghostty_config_t(nullptr); },
       [&bindings](const QString& binding) { bindings.append(binding); },
       [&windows]() { ++windows; }});

  auto* item = qApp->findChild<KStatusNotifierItem*>(
      QStringLiteral("qhostty-kde-tray"));
  QVERIFY(item != nullptr);
  QCOMPARE(item->status(), KStatusNotifierItem::Active);
  QVERIFY(!item->iconName().isEmpty());

  // A click on the icon is the drop-down's key.
  emit item->activateRequested(true, QPoint());
  QCOMPARE(bindings, QStringList{QStringLiteral("toggle_quick_terminal")});

  QMenu* menu = item->contextMenu();
  QVERIFY(menu != nullptr);
  QStringList titles;
  for (const QAction* action : menu->actions()) {
    titles.append(action->isSeparator()
                      ? QStringLiteral("-")
                      : action->text().remove(QLatin1Char('&')));
  }
  QCOMPARE(titles,
           QStringList({"Show or Hide the Drop-down Terminal", "New Window",
                        "-", "Configure Qhostty…", "-", "Quit"}));

  // The menu works with no window open: it needs no window's bindings.
  menu->findChild<QAction*>(QStringLiteral("qhostty-kde-tray-new-window"))
      ->trigger();
  QCOMPARE(windows, 1);
  menu->findChild<QAction*>(QStringLiteral("qhostty-kde-tray-toggle"))
      ->trigger();
  QCOMPARE(bindings.size(), 2);
}

int main(int argc, char** argv) {
  QApplication app(argc, argv);
  TrayIconTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_TrayIcon.moc"

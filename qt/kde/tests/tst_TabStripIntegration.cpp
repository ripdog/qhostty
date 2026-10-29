// Checks the hooks as MainWindow wires them, not the hooks alone.

#include "GhosttyApp.h"
#include "KdeHooks.h"
#include "MainWindow.h"
#include "Profiles.h"
#include "TabMonitor.h"
#include "TerminalTab.h"
#include "TerminalWidget.h"

#include <QApplication>
#include <QStackedWidget>
#include <QTemporaryDir>
#include <QTabBar>
#include <QToolButton>
#include <QtTest>

class TabStripIntegrationTest : public QObject {
  Q_OBJECT

 private slots:
  void newTabButtonAddsATab();
  void preventClosingBlocksManualCloses();
  void shellExitStillClosesAProtectedTab();
  void profileTabAndItsSplitsKeepTheirProfile();
  void activityMonitoringMarksBackgroundTabsOnce();
  void silenceMonitoringWaitsForQuiet();
  void lockAndMonitorMarkersShareTheIcon();
};

namespace {

QTabBar* tabBarOf(MainWindow& window) {
  return window.findChild<QTabBar*>(QStringLiteral("qhostty-tabs"));
}

void protect(MainWindow& window, int index) {
  auto* tab = qobject_cast<TerminalTab*>(
      window.findChild<QStackedWidget*>()->widget(index));
  tab->setProperty(qhosttykde::preventClosingProperty, true);
}

}  // namespace

void TabStripIntegrationTest::newTabButtonAddsATab() {
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  QTabBar* tabBar = tabBarOf(window);
  QCOMPARE(tabBar->count(), 1);

  // The KDE build shows the strip even with one tab: the main menu is on it.
  auto* button =
      window.findChild<QToolButton*>(QStringLiteral("qhostty-kde-new-tab"));
  QVERIFY(button != nullptr);
  QVERIFY(button->isVisible());
  QVERIFY(window.findChild<QToolButton*>(
              QStringLiteral("qhostty-kde-main-menu-button"))
              ->isVisible());

  button->click();
  QCOMPARE(tabBar->count(), 2);
  QVERIFY(button->isVisible());
}

void TabStripIntegrationTest::profileTabAndItsSplitsKeepTheirProfile() {
  QTemporaryDir dir;
  qputenv("QHOSTTY_SETTINGS_FILE",
          QFile::encodeName(dir.filePath(QStringLiteral("settings.conf"))));
  QVERIFY(qhosttykde::createProfile(QStringLiteral("Build")));
  QFile profile(qhosttykde::profilePath(QStringLiteral("Build")));
  QVERIFY(profile.open(QIODevice::WriteOnly));
  profile.write("command = /bin/true\nworking-directory = /tmp\n");
  profile.close();

  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  QTabBar* tabBar = tabBarOf(window);
  QCOMPARE(tabBar->count(), 1);

  window.addProfileTab(QStringLiteral("Build"));
  QCOMPARE(tabBar->count(), 2);
  TerminalWidget* terminal = window.currentTab()->activeTerminal();
  QCOMPARE(terminal->property("qhosttyProfile").toString(),
           QStringLiteral("Build"));
  // The first tab has none.
  QVERIFY(qobject_cast<TerminalTab*>(window.findChild<QStackedWidget*>()
                                         ->widget(0))
              ->activeTerminal()
              ->property("qhosttyProfile")
              .toString()
              .isEmpty());

  // A split starts with its source's profile.
  TerminalWidget* split =
      window.currentTab()->newSplit(terminal, GHOSTTY_SPLIT_DIRECTION_RIGHT);
  QCOMPARE(split->property("qhosttyProfile").toString(),
           QStringLiteral("Build"));

  // Switching back to the default removes it.
  QVERIFY(ghostty.applyProfile(split, QString()));
  QVERIFY(split->property("qhosttyProfile").toString().isEmpty());
}

namespace {

// A terminal in the tab at `index` reports output, as the core does.
void outputIn(MainWindow& window, int index) {
  auto* tab = qobject_cast<TerminalTab*>(
      window.findChild<QStackedWidget*>()->widget(index));
  ghostty_action_s action{};
  action.tag = GHOSTTY_ACTION_OUTPUT_ACTIVITY;
  QVERIFY(tab->activeTerminal()->handleAction(action).value_or(false));
}

QString attentionOf(MainWindow& window, int index) {
  return window.findChild<QStackedWidget*>()
      ->widget(index)
      ->property(qhosttykde::tabAttentionProperty)
      .toString();
}

}  // namespace

void TabStripIntegrationTest::activityMonitoringMarksBackgroundTabsOnce() {
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  window.addTab();
  QTabBar* tabBar = tabBarOf(window);
  QWidget* first = window.findChild<QStackedWidget*>()->widget(0);
  // The new tab is current; watch the first.
  qhosttykde::setMonitorActivity(tabBar, 0, first, true);

  outputIn(window, 0);
  QCOMPARE(attentionOf(window, 0), QStringLiteral("activity"));
  QVERIFY(!tabBar->tabIcon(0).isNull() || QIcon::themeName().isEmpty());
  // The tab that is not monitored stays plain.
  outputIn(window, 1);
  QVERIFY(attentionOf(window, 1).isEmpty());

  // Looking at the tab clears the marker; output while it is shown does not
  // set it again.
  tabBar->setCurrentIndex(0);
  QVERIFY(attentionOf(window, 0).isEmpty());
  outputIn(window, 0);
  QVERIFY(attentionOf(window, 0).isEmpty());

  // Turning monitoring off clears a pending marker.
  tabBar->setCurrentIndex(1);
  outputIn(window, 0);
  QCOMPARE(attentionOf(window, 0), QStringLiteral("activity"));
  qhosttykde::setMonitorActivity(tabBar, 0, first, false);
  QVERIFY(attentionOf(window, 0).isEmpty());
}

void TabStripIntegrationTest::silenceMonitoringWaitsForQuiet() {
  qhosttykde::setSilenceInterval(60);
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  window.addTab();
  QTabBar* tabBar = tabBarOf(window);
  QWidget* first = window.findChild<QStackedWidget*>()->widget(0);
  qhosttykde::setMonitorSilence(tabBar, 0, first, true);

  // Output keeps pushing the deadline back.
  for (int round = 0; round < 3; ++round) {
    QTest::qWait(30);
    outputIn(window, 0);
  }
  QVERIFY(attentionOf(window, 0).isEmpty());

  QTRY_COMPARE_WITH_TIMEOUT(attentionOf(window, 0), QStringLiteral("silence"),
                            1000);
  // Output ends the silence.
  outputIn(window, 0);
  QVERIFY(attentionOf(window, 0).isEmpty());

  // The tab being shown does not get a marker.
  tabBar->setCurrentIndex(0);
  outputIn(window, 0);
  QTest::qWait(150);
  QVERIFY(attentionOf(window, 0).isEmpty());

  // Off means off.
  tabBar->setCurrentIndex(1);
  outputIn(window, 0);
  qhosttykde::setMonitorSilence(tabBar, 0, first, false);
  QTest::qWait(150);
  QVERIFY(attentionOf(window, 0).isEmpty());
  qhosttykde::setSilenceInterval(qhosttykde::defaultSilenceMs);
}

void TabStripIntegrationTest::lockAndMonitorMarkersShareTheIcon() {
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  window.addTab();
  QTabBar* tabBar = tabBarOf(window);
  QWidget* first = window.findChild<QStackedWidget*>()->widget(0);
  const QIcon lock = QIcon::fromTheme(QStringLiteral("object-locked"));

  first->setProperty(qhosttykde::preventClosingProperty, true);
  qhosttykde::setMonitorActivity(tabBar, 0, first, true);
  outputIn(window, 0);
  qhosttykde::updateTabIcon(tabBar, 0, first);
  // The lock wins over the marker while the tab is protected.
  QCOMPARE(tabBar->tabIcon(0).cacheKey(), lock.cacheKey());
  // The marker still clears on a visit.
  tabBar->setCurrentIndex(0);
  QVERIFY(attentionOf(window, 0).isEmpty());
  QCOMPARE(tabBar->tabIcon(0).cacheKey(), lock.cacheKey());
  first->setProperty(qhosttykde::preventClosingProperty, false);
  qhosttykde::updateTabIcon(tabBar, 0, first);
  QVERIFY(tabBar->tabIcon(0).isNull());
}

void TabStripIntegrationTest::preventClosingBlocksManualCloses() {
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  window.addTab();
  QTabBar* tabBar = tabBarOf(window);
  QCOMPARE(tabBar->count(), 2);
  protect(window, 1);
  TerminalWidget* terminal = window.currentTab()->activeTerminal();

  // The tab's close button.
  emit tabBar->tabCloseRequested(1);
  QCOMPARE(tabBar->count(), 2);

  // The close_tab binding.
  ghostty_action_s action{};
  action.tag = GHOSTTY_ACTION_CLOSE_TAB;
  action.action.close_tab_mode = GHOSTTY_ACTION_CLOSE_TAB_MODE_THIS;
  QVERIFY(window.handleAction(terminal, action).value_or(false));
  QCOMPARE(tabBar->count(), 2);

  // Closing the terminal by hand, even though it is the last one.
  terminal->requestClose(true);
  QCOMPARE(tabBar->count(), 2);
}

void TabStripIntegrationTest::shellExitStillClosesAProtectedTab() {
  GhosttyApp ghostty;
  QVERIFY(ghostty.initialize());
  MainWindow window(&ghostty);
  window.show();
  window.addTab();
  QTabBar* tabBar = tabBarOf(window);
  protect(window, 1);
  TerminalWidget* terminal = window.currentTab()->activeTerminal();

  terminal->requestClose(false);
  QCOMPARE(tabBar->count(), 1);
}

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  TabStripIntegrationTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_TabStripIntegration.moc"

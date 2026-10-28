// Checks the hooks as MainWindow wires them, not the hooks alone.

#include "GhosttyApp.h"
#include "KdeHooks.h"
#include "MainWindow.h"
#include "TerminalTab.h"
#include "TerminalWidget.h"

#include <QApplication>
#include <QStackedWidget>
#include <QTabBar>
#include <QToolButton>
#include <QtTest>

class TabStripIntegrationTest : public QObject {
  Q_OBJECT

 private slots:
  void newTabButtonAddsATab();
  void preventClosingBlocksManualCloses();
  void shellExitStillClosesAProtectedTab();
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

#include "KdeHooks.h"

#include <QAction>
#include <QApplication>
#include <QBoxLayout>
#include <QFile>
#include <QMenu>
#include <QTemporaryDir>
#include <QTabBar>
#include <QToolButton>
#include <QtTest>

namespace {

QAction* entry(QMenu* menu, const QString& text) {
  for (QAction* action : menu->actions()) {
    if (action->text().section(QLatin1Char('\t'), 0, 0) == text) {
      return action;
    }
  }
  return nullptr;
}

}  // namespace

class TabStripTest : public QObject {
  Q_OBJECT

 private slots:
  void newTabButtonRunsTheWindowsNewTab();
  void stripFollowsTheTabBarVisibility();
  void pinButtonPinsTheWindow();
  void stripMovesBelowTheTerminals();
  void mainMenuHasHelpQuickOptionsAndSettings();
  void mainMenuRunsBindingsAndFollowsFullScreen();
  void menuHasKonsoleSessionEntries();
  void moveEntriesAreDisabledAtTheEnds();
  void allowMouseTrackingFollowsTheTerminal();
  void preventClosingProtectsTheTabAndItsTerminals();
  void shellExitIsNotPrevented();
};

void TabStripTest::newTabButtonRunsTheWindowsNewTab() {
  QWidget window;
  auto* tabBar = new QTabBar(&window);
  int created = 0;
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); },
               [&created]() { ++created; }, [](const QString&) {}});
  QCOMPARE(tabBar->parentWidget(), strip);

  auto* button = strip->findChild<QToolButton*>(
      QStringLiteral("qhostty-kde-new-tab"));
  QVERIFY(button != nullptr);
  QVERIFY(!button->icon().isNull());
  button->click();
  QCOMPARE(created, 1);
}

void TabStripTest::stripFollowsTheTabBarVisibility() {
  QWidget window;
  auto* tabBar = new QTabBar(&window);
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [](const QString&) {}});
  window.show();
  QVERIFY(strip->isVisible());

  // The window hides the tab bar itself, not the strip.
  tabBar->setVisible(false);
  QVERIFY(!strip->isVisible());
  tabBar->setVisible(true);
  QVERIFY(strip->isVisible());
  QVERIFY(tabBar->isVisible());
}

void TabStripTest::pinButtonPinsTheWindow() {
  QWidget window;
  auto* plainBar = new QTabBar(&window);
  QWidget* plain = qhosttykde::wrapTabBar(
      plainBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
                 [](const QString&) {}});
  QVERIFY(plain->findChild<QToolButton*>(
              QStringLiteral("qhostty-kde-pin-button")) == nullptr);

  auto* tabBar = new QTabBar(&window);
  QList<bool> pinned;
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [](const QString&) {}, {},
               [&pinned](bool on) { pinned.append(on); }});
  auto* pin = strip->findChild<QToolButton*>(
      QStringLiteral("qhostty-kde-pin-button"));
  QVERIFY(pin != nullptr);
  QVERIFY(pin->isCheckable());
  window.show();
  QVERIFY(!pin->isVisible());

  qhosttykde::showPinButton(tabBar, true);
  QVERIFY(pin->isVisible());
  pin->click();
  pin->click();
  QCOMPARE(pinned, (QList<bool>{true, false}));

  qhosttykde::showPinButton(tabBar, false);
  QVERIFY(!pin->isVisible());
}

namespace {

QMenu* mainMenuOf(QWidget* strip) {
  auto* button = strip->findChild<QToolButton*>(
      QStringLiteral("qhostty-kde-main-menu-button"));
  return button != nullptr ? button->menu() : nullptr;
}

struct MenuFixture {
  QTabBar tabBar;
  QWidget tab;
  QMenu menu;
  QStringList ran;
  int closed = 0;
  QAction* detach = nullptr;

  explicit MenuFixture(int index, int count = 3) {
    for (int i = 0; i < count; ++i) {
      tabBar.addTab(QStringLiteral("tab %1").arg(i));
    }
    detach = menu.addAction(QStringLiteral("Detach Tab"));
    qhosttykde::extendTabMenu(
        &menu, {[]() { return ghostty_config_t(nullptr); }, &tabBar, index,
                &tab,
                [this](const QString& binding) { ran.append(binding); },
                [this]() { ++closed; }});
  }
};

}  // namespace

void TabStripTest::stripMovesBelowTheTerminals() {
  QTemporaryDir dir;
  QFile file(dir.filePath(QStringLiteral("config")));
  QVERIFY(file.open(QIODevice::WriteOnly));
  file.write("gtk-tabs-location = bottom\n");
  file.close();
  ghostty_config_t bottom = ghostty_config_new();
  ghostty_config_load_file(bottom, QFile::encodeName(file.fileName()).constData());
  ghostty_config_finalize(bottom);
  ghostty_config_t top = ghostty_config_new();
  ghostty_config_finalize(top);

  QWidget window;
  auto* layout = new QVBoxLayout(&window);
  auto* tabBar = new QTabBar(&window);
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [](const QString&) {}});
  auto* terminals = new QWidget(&window);
  layout->addWidget(strip);
  layout->addWidget(terminals, 1);

  qhosttykde::applyTabBarLocation(tabBar, top);
  QCOMPARE(layout->indexOf(strip), 0);
  QCOMPARE(tabBar->shape(), QTabBar::RoundedNorth);

  qhosttykde::applyTabBarLocation(tabBar, bottom);
  QCOMPARE(layout->indexOf(strip), 1);
  QCOMPARE(layout->indexOf(terminals), 0);
  QCOMPARE(tabBar->shape(), QTabBar::RoundedSouth);

  qhosttykde::applyTabBarLocation(tabBar, top);
  QCOMPARE(layout->indexOf(strip), 0);
  QCOMPARE(tabBar->shape(), QTabBar::RoundedNorth);

  ghostty_config_free(bottom);
  ghostty_config_free(top);
}

void TabStripTest::mainMenuHasHelpQuickOptionsAndSettings() {
  QWidget window;
  auto* tabBar = new QTabBar(&window);
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [](const QString&) {}});
  QMenu* menu = mainMenuOf(strip);
  QVERIFY(menu != nullptr);

  QStringList titles;
  for (const QAction* action : menu->actions()) {
    titles.append(action->isSeparator() && action->text().isEmpty()
                      ? QStringLiteral("-")
                      : action->text().remove(QLatin1Char('&')));
  }
  // KHelpMenu supplies the first three; their wording is KDE's.
  QVERIFY2(titles.size() == 14, qPrintable(titles.join(QLatin1Char('|'))));
  QVERIFY(titles.at(1).contains(QStringLiteral("About Obake")));
  QVERIFY(titles.at(2).contains(QStringLiteral("About KDE")));
  QCOMPARE(titles.mid(3),
           QStringList({"Quick Options", "Full Screen Mode",
                        "Command Palette", "Settings",
                        "Configure Obake…", "Configure Notifications…",
                        "Manage Profiles…", "Open Configuration File", "Reload Configuration",
                        "-", "Quit"}));
}

void TabStripTest::mainMenuRunsBindingsAndFollowsFullScreen() {
  QWidget window;
  auto* tabBar = new QTabBar(&window);
  QStringList ran;
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [&ran](const QString& binding) { ran.append(binding); }});
  QMenu* menu = mainMenuOf(strip);
  QVERIFY(menu != nullptr);

  entry(menu, QStringLiteral("Command Palette"))->trigger();
  entry(menu, QStringLiteral("Reload Configuration"))->trigger();
  entry(menu, QStringLiteral("Quit"))->trigger();
  QCOMPARE(ran, QStringList({"toggle_command_palette", "reload_config",
                             "quit"}));

  // The check mark reflects the window, which may have been changed by a
  // keybind since the menu was last open.
  QAction* fullScreen = entry(menu, QStringLiteral("Full Screen Mode"));
  QVERIFY(fullScreen->isCheckable());
  window.show();
  emit menu->aboutToShow();
  QVERIFY(!fullScreen->isChecked());
  window.showFullScreen();
  QTRY_VERIFY(window.isFullScreen());
  emit menu->aboutToShow();
  QVERIFY(fullScreen->isChecked());
}

void TabStripTest::menuHasKonsoleSessionEntries() {
  MenuFixture f(1);
  QStringList titles;
  for (const QAction* action : f.menu.actions()) {
    titles.append(action->isSeparator() ? QStringLiteral("-")
                                        : action->text());
  }
  QCOMPARE(titles,
           QStringList({"Split Left/Right", "Split Top/Bottom", "-",
                        "Rename Session…", "Prevent Closing",
                        "Monitor for Activity", "Monitor for Silence", "-",
                        "Move Session Left", "Move Session Right",
                        "Detach Tab", "-", "Close Active Terminal",
                        "Close Session"}));

  entry(&f.menu, QStringLiteral("Split Left/Right"))->trigger();
  entry(&f.menu, QStringLiteral("Split Top/Bottom"))->trigger();
  entry(&f.menu, QStringLiteral("Rename Session…"))->trigger();
  entry(&f.menu, QStringLiteral("Close Active Terminal"))->trigger();
  QCOMPARE(f.ran, QStringList({"new_split:right", "new_split:down",
                               "prompt_tab_title", "close_surface"}));

  // Close Session goes through the window, which honours Prevent Closing.
  entry(&f.menu, QStringLiteral("Close Session"))->trigger();
  QCOMPARE(f.closed, 1);
}

void TabStripTest::allowMouseTrackingFollowsTheTerminal() {
  QTabBar tabBar;
  tabBar.addTab(QStringLiteral("tab"));
  QWidget tab;
  QStringList ran;
  bool tracking = true;
  const auto open = [&](QMenu& menu, bool offerIt) {
    menu.addAction(QStringLiteral("Detach Tab"));
    qhosttykde::TabMenuContext context{
        []() { return ghostty_config_t(nullptr); }, &tabBar, 0, &tab,
        [&ran](const QString& binding) { ran.append(binding); }, []() {}};
    if (offerIt) {
      context.mouseTracking = [&tracking]() { return tracking; };
    }
    qhosttykde::extendTabMenu(&menu, context);
  };

  QMenu menu;
  open(menu, true);
  QAction* action = entry(&menu, QStringLiteral("Allow Mouse Tracking"));
  QVERIFY(action != nullptr);
  QVERIFY(action->isCheckable());
  QVERIFY(action->isChecked());
  action->trigger();
  QCOMPARE(ran, QStringList{QStringLiteral("toggle_mouse_reporting")});

  // The menu is built each time it opens, so it shows the terminal's state.
  tracking = false;
  QMenu again;
  open(again, true);
  QVERIFY(!entry(&again, QStringLiteral("Allow Mouse Tracking"))->isChecked());

  // A frontend that cannot say what the state is does not get the entry.
  QMenu without;
  open(without, false);
  QVERIFY(entry(&without, QStringLiteral("Allow Mouse Tracking")) == nullptr);
}

void TabStripTest::moveEntriesAreDisabledAtTheEnds() {
  {
    MenuFixture first(0);
    QVERIFY(!entry(&first.menu, QStringLiteral("Move Session Left"))
                 ->isEnabled());
    QVERIFY(entry(&first.menu, QStringLiteral("Move Session Right"))
                ->isEnabled());
  }
  {
    MenuFixture last(2);
    QVERIFY(entry(&last.menu, QStringLiteral("Move Session Left"))
                ->isEnabled());
    QVERIFY(!entry(&last.menu, QStringLiteral("Move Session Right"))
                 ->isEnabled());
  }
  MenuFixture middle(1);
  entry(&middle.menu, QStringLiteral("Move Session Right"))->trigger();
  QCOMPARE(middle.tabBar.tabText(2), QStringLiteral("tab 1"));
}

void TabStripTest::preventClosingProtectsTheTabAndItsTerminals() {
  MenuFixture f(1);
  auto* terminal = new QWidget(&f.tab);
  QAction* prevent = entry(&f.menu, QStringLiteral("Prevent Closing"));
  QVERIFY(prevent->isCheckable());
  QVERIFY(!prevent->isChecked());
  QVERIFY(!qhosttykde::closePrevented(&f.tab));

  prevent->toggle();
  QVERIFY(qhosttykde::closePrevented(&f.tab));
  QVERIFY(qhosttykde::closePrevented(terminal));
  QVERIFY(!f.tabBar.tabIcon(1).isNull());
  QVERIFY(f.tabBar.tabIcon(0).isNull());

  prevent->toggle();
  QVERIFY(!qhosttykde::closePrevented(&f.tab));
  QVERIFY(f.tabBar.tabIcon(1).isNull());
}

void TabStripTest::shellExitIsNotPrevented() {
  MenuFixture f(0);
  entry(&f.menu, QStringLiteral("Prevent Closing"))->toggle();
  QVERIFY(qhosttykde::closePrevented(&f.tab));
  // The window calls this before closing a tab whose shell exited.
  qhosttykde::allowClose(&f.tab);
  QVERIFY(!qhosttykde::closePrevented(&f.tab));
}

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  TabStripTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_TabStrip.moc"

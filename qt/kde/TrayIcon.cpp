#include "KdeHooks.h"

#include "MainMenu.h"
#include "SettingsDialog.h"

#include <KLocalizedString>
#include <KStandardAction>
#include <KStatusNotifierItem>

#include <QAction>
#include <QCoreApplication>
#include <QIcon>
#include <QMenu>

namespace qhosttykde {

void installTrayIcon(TrayContext context) {
  // Tests that start the whole application run without desktop extras.
  if (qEnvironmentVariableIntValue("QHOSTTY_DISABLE_GLOBAL_SHORTCUTS") != 0) {
    return;
  }
  ensureAboutData();
  auto* item = new KStatusNotifierItem(QStringLiteral("qhostty"),
                                       QCoreApplication::instance());
  item->setObjectName(QStringLiteral("qhostty-kde-tray"));
  item->setCategory(KStatusNotifierItem::ApplicationStatus);
  item->setStatus(KStatusNotifierItem::Active);
  item->setTitle(i18n("Qhostty"));
  item->setIconByName(QStringLiteral("io.github.angristan.qhostty"));
  if (item->iconName().isEmpty() ||
      QIcon::fromTheme(item->iconName()).isNull()) {
    item->setIconByName(QStringLiteral("utilities-terminal"));
  }
  item->setToolTip(item->iconName(), i18n("Qhostty"),
                   i18n("Click to show or hide the drop-down terminal"));
  // The menu has its own Quit, which goes through Ghostty's quit handling.
  item->setStandardActionsEnabled(false);

  auto* menu = new QMenu;
  QAction* toggle =
      menu->addAction(QIcon::fromTheme(QStringLiteral("window-duplicate")),
                      i18n("Show or Hide the Drop-down Terminal"));
  toggle->setObjectName(QStringLiteral("qhostty-kde-tray-toggle"));
  QAction* newWindow = menu->addAction(
      QIcon::fromTheme(QStringLiteral("window-new")), i18n("New Window"));
  newWindow->setObjectName(QStringLiteral("qhostty-kde-tray-new-window"));
  menu->addSeparator();
  QAction* configure = KStandardAction::preferences(
      menu,
      [context]() {
        showSettingsDialog(nullptr, {context.config, []() {},
                                     context.runBinding});
      },
      menu);
  configure->setObjectName(QStringLiteral("qhostty-kde-tray-configure"));
  menu->addAction(configure);
  menu->addSeparator();
  QAction* quit = menu->addAction(
      QIcon::fromTheme(QStringLiteral("application-exit")), i18n("Quit"));
  quit->setObjectName(QStringLiteral("qhostty-kde-tray-quit"));
  item->setContextMenu(menu);

  const auto toggleDropDown = [context]() {
    context.runBinding(QStringLiteral("toggle_quick_terminal"));
  };
  QObject::connect(toggle, &QAction::triggered, item, toggleDropDown);
  QObject::connect(newWindow, &QAction::triggered, item, context.newWindow);
  QObject::connect(quit, &QAction::triggered, item,
                   []() { QCoreApplication::quit(); });
  // A click on the icon is the same as the drop-down's key.
  QObject::connect(item, &KStatusNotifierItem::activateRequested, item,
                   toggleDropDown);
}

}  // namespace qhosttykde

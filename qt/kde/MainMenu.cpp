#include "MainMenu.h"

#include "SettingsDialog.h"
#include "ShortcutHints.h"

#include <KAboutData>
#include <KHelpMenu>
#include <KLocalizedString>
#include <KNotifyConfigWidget>
#include <KStandardAction>

#include <QAction>
#include <QApplication>
#include <QIcon>
#include <QMenu>

namespace qhosttykde {

namespace {

// Where "Report Bug…" goes. The fork's repository, until it is renamed.
const QString bugReportUrl =
    QStringLiteral("https://github.com/ripdog/qhostty/issues");

KAboutData aboutData() {
  KAboutData about(QStringLiteral("qhostty"), QStringLiteral("Qhostty"),
                   QStringLiteral("0.1.0"),
                   i18n("A Qt frontend for the Ghostty terminal, with KDE "
                        "integration."),
                   KAboutLicense::MIT);
  about.setOrganizationDomain("angristan.github.io");
  about.setDesktopFileName(QStringLiteral("io.github.angristan.qhostty"));
  about.setHomepage(QStringLiteral("https://github.com/angristan/qhostty"));
  about.setBugAddress(bugReportUrl.toUtf8());
  about.addCredit(i18n("The Ghostty contributors"),
                  i18n("The terminal emulator this application is built on"),
                  QString(), QStringLiteral("https://ghostty.org"));
  return about;
}

QAction* addEntry(QMenu* menu,
                  const QString& text,
                  const QString& icon,
                  const QString& binding,
                  const TabStripContext& context) {
  QAction* action = menu->addAction(QIcon::fromTheme(icon), text);
  action->setProperty(bindingProperty, binding);
  QObject::connect(action, &QAction::triggered, action,
                   [context, binding]() { context.runBinding(binding); });
  return action;
}

}  // namespace

void ensureAboutData() {
  static const bool once = []() {
    KAboutData::setApplicationData(aboutData());
    return true;
  }();
  Q_UNUSED(once);
}

QMenu* createMainMenu(QWidget* parent, const TabStripContext& context) {
  ensureAboutData();

  auto* menu = new QMenu(parent);
  menu->setObjectName(QStringLiteral("qhostty-kde-main-menu"));

  // Help. KHelpMenu makes the actions when its menu is first asked for.
  auto* help = new KHelpMenu(parent, KAboutData::applicationData());
  help->menu();
  for (const KHelpMenu::MenuId id :
       {KHelpMenu::menuReportBug, KHelpMenu::menuAboutApp,
        KHelpMenu::menuAboutKDE}) {
    if (QAction* action = help->action(id)) {
      menu->addAction(action);
    }
  }

  menu->addSection(i18n("Quick Options"));
  QAction* fullScreen = addEntry(menu, i18n("Full Screen Mode"),
                                 QStringLiteral("view-fullscreen"),
                                 QStringLiteral("toggle_fullscreen"), context);
  fullScreen->setCheckable(true);
  fullScreen->setObjectName(QStringLiteral("qhostty-kde-full-screen"));
  addEntry(menu, i18n("Command Palette"), QStringLiteral("system-search"),
           QStringLiteral("toggle_command_palette"), context);

  menu->addSection(i18n("Settings"));
  QAction* configure = KStandardAction::preferences(
      parent, [parent, context]() { showSettingsDialog(parent, context); },
      menu);
  configure->setObjectName(QStringLiteral("qhostty-kde-configure"));
  menu->addAction(configure);
  QAction* notifications = KStandardAction::configureNotifications(
      parent,
      [parent]() {
        KNotifyConfigWidget::configure(parent, QStringLiteral("qhostty"));
      },
      menu);
  notifications->setObjectName(QStringLiteral("qhostty-kde-notifications"));
  menu->addAction(notifications);
  QAction* profiles = menu->addAction(
      QIcon::fromTheme(QStringLiteral("configure")), i18n("Manage Profiles…"));
  profiles->setObjectName(QStringLiteral("qhostty-kde-manage-profiles"));
  QObject::connect(profiles, &QAction::triggered, parent, [parent, context]() {
    showSettingsDialog(parent, context, profilesPage);
  });
  addEntry(menu, i18n("Open Configuration File"),
           QStringLiteral("document-edit"),
           QStringLiteral("open_config"), context);
  addEntry(menu, i18n("Reload Configuration"), QStringLiteral("view-refresh"),
           QStringLiteral("reload_config"), context);

  menu->addSeparator();
  addEntry(menu, i18n("Quit"), QStringLiteral("application-exit"),
           QStringLiteral("quit"), context);

  prepareShortcutHints(menu);
  QObject::connect(menu, &QMenu::aboutToShow, menu,
                   [menu, fullScreen, config = context.config]() {
                     // The state lives in the window, not in the entry.
                     if (QWidget* window = menu->parentWidget() != nullptr
                                               ? menu->parentWidget()->window()
                                               : nullptr) {
                       fullScreen->setChecked(window->isFullScreen());
                     }
                     if (ghostty_config_t current = config ? config() : nullptr) {
                       showShortcutHints(menu, current);
                     }
                   });
  return menu;
}

}  // namespace qhosttykde

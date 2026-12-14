#include "KdeHooks.h"

#include "KeySequenceFromTrigger.h"
#include "MainMenu.h"
#include "Profiles.h"
#include "SettingsDialog.h"
#include "ShortcutHints.h"
#include "TabMonitor.h"

#include <KLocalizedString>

#include <QAction>
#include <QBoxLayout>
#include <QTabBar>
#include <QCursor>
#include <QEvent>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QMenu>
#include <QSizePolicy>
#include <QToolButton>
#include <QToolTip>

#include <cstring>
#include <utility>

namespace qhosttykde {

namespace {

constexpr const char* pinButtonName = "qhostty-kde-pin-button";

// Keeps the strip's visibility equal to the tab bar's own. The window hides
// the tab bar by calling setVisible on it, which a plain parent would not
// pass on to the button beside it.
class FollowVisibility : public QObject {
 public:
  FollowVisibility(QWidget* source, QWidget* follower)
      : QObject(follower), m_follower(follower) {
    source->installEventFilter(this);
  }

 protected:
  bool eventFilter(QObject* watched, QEvent* event) override {
    // Sent for an explicit show or hide, even while the parent is hidden.
    if (event->type() == QEvent::ShowToParent) {
      m_follower->show();
    } else if (event->type() == QEvent::HideToParent) {
      m_follower->hide();
    }
    return QObject::eventFilter(watched, event);
  }

 private:
  QWidget* m_follower;
};

QString newTabToolTip(const ConfigGetter& config) {
  const QString text = i18n("New Tab");
  ghostty_config_t current = config ? config() : nullptr;
  if (current == nullptr) {
    return text;
  }
  const char* binding = "new_tab";
  const QKeySequence sequence = keySequenceFromTrigger(
      ghostty_config_trigger(current, binding, std::strlen(binding)));
  return sequence.isEmpty()
             ? text
             : text + QStringLiteral(" (%1)").arg(
                          sequence.toString(QKeySequence::NativeText));
}

QAction* addEntry(QMenu* menu,
                  const QString& text,
                  const QString& icon,
                  const QString& binding) {
  QAction* action = menu->addAction(QIcon::fromTheme(icon), text);
  if (!binding.isEmpty()) {
    action->setProperty(bindingProperty, binding);
  }
  return action;
}

}  // namespace

QWidget* wrapTabBar(QTabBar* tabBar, TabStripContext context) {
  auto* strip = new QWidget(tabBar->parentWidget());
  strip->setObjectName(QStringLiteral("qhostty-kde-tab-strip"));
  auto* layout = new QHBoxLayout(strip);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->setSpacing(0);

  auto* newTab = new QToolButton(strip);
  newTab->setObjectName(QStringLiteral("qhostty-kde-new-tab"));
  newTab->setAutoRaise(true);
  newTab->setIcon(QIcon::fromTheme(QStringLiteral("tab-new")));
  newTab->setToolTip(newTabToolTip(context.config));
  newTab->setFocusPolicy(Qt::NoFocus);
  // The arrow lists the profiles to open a tab with.
  auto* profileMenu = new QMenu(newTab);
  profileMenu->setObjectName(QStringLiteral("qhostty-kde-new-tab-menu"));
  QObject::connect(
      profileMenu, &QMenu::aboutToShow, profileMenu, [profileMenu, context]() {
        profileMenu->clear();
        for (const QString& name : profileNames()) {
          QAction* action = profileMenu->addAction(
              QIcon::fromTheme(QStringLiteral("utilities-terminal")), name);
          QObject::connect(action, &QAction::triggered, profileMenu,
                           [context, name]() {
                             if (context.newTabWithProfile) {
                               context.newTabWithProfile(name);
                             }
                           });
        }
        if (!profileMenu->isEmpty()) {
          profileMenu->addSeparator();
        }
        QAction* manage = profileMenu->addAction(
            QIcon::fromTheme(QStringLiteral("configure")),
            i18n("Manage Profiles…"));
        QObject::connect(manage, &QAction::triggered, profileMenu,
                         [profileMenu, context]() {
                           showSettingsDialog(profileMenu->parentWidget(),
                                              context, profilesPage);
                         });
      });
  newTab->setMenu(profileMenu);
  newTab->setPopupMode(QToolButton::MenuButtonPopup);
  QObject::connect(newTab, &QToolButton::clicked, newTab,
                   [newTab, config = context.config,
                    action = std::move(context.newTab)]() {
                     action();
                     // Config reloads can rebind the key.
                     newTab->setToolTip(newTabToolTip(config));
                   });

  auto* mainMenu = new QToolButton(strip);
  mainMenu->setObjectName(QStringLiteral("qhostty-kde-main-menu-button"));
  mainMenu->setAutoRaise(true);
  mainMenu->setIcon(QIcon::fromTheme(QStringLiteral("application-menu")));
  mainMenu->setToolTip(i18n("Main Menu"));
  mainMenu->setPopupMode(QToolButton::InstantPopup);
  mainMenu->setFocusPolicy(Qt::NoFocus);
  mainMenu->setMenu(createMainMenu(strip, context));
  // The menu indicator would double up with the icon.
  mainMenu->setStyleSheet(
      QStringLiteral("QToolButton::menu-indicator { image: none; }"));

  QList<QToolButton*> buttons{newTab, mainMenu};
  QToolButton* pin = nullptr;
  if (context.setPinned) {
    pin = new QToolButton(strip);
    pin->setObjectName(QLatin1String(pinButtonName));
    pin->setAutoRaise(true);
    pin->setCheckable(true);
    pin->setIcon(QIcon::fromTheme(QStringLiteral("window-pin")));
    pin->setToolTip(i18n("Keep Open When Focus Is Lost"));
    pin->setFocusPolicy(Qt::NoFocus);
    // Shown by showPinButton once the window says it hides on focus loss.
    pin->setVisible(false);
    QObject::connect(pin, &QToolButton::toggled, pin,
                     [setPinned = context.setPinned](bool on) {
                       setPinned(on);
                     });
    buttons.append(pin);
  }

  // The strip is as tall as the tab bar, and the buttons fill it. Their own
  // size hint would make it taller than the tab bar and let them overhang.
  for (QToolButton* button : buttons) {
    button->setFixedWidth(button->sizeHint().width());
    button->setSizePolicy(QSizePolicy::Fixed, QSizePolicy::Ignored);
  }

  layout->addWidget(newTab);
  tabBar->setParent(strip);
  layout->addWidget(tabBar, 1);
  if (pin != nullptr) {
    layout->addWidget(pin);
  }
  layout->addWidget(mainMenu);

  watchCurrentTab(tabBar);
  strip->setVisible(!tabBar->isHidden());
  new FollowVisibility(tabBar, strip);
  return strip;
}

void showPinButton(QTabBar* tabBar, bool visible) {
  QWidget* strip = tabBar->parentWidget();
  if (strip == nullptr ||
      strip->objectName() != QLatin1String("qhostty-kde-tab-strip")) {
    return;
  }
  if (auto* pin = strip->findChild<QToolButton*>(
          QLatin1String(pinButtonName), Qt::FindDirectChildrenOnly)) {
    pin->setVisible(visible);
  }
}

void applyTabBarLocation(QTabBar* tabBar, ghostty_config_t config) {
  QWidget* strip = tabBar->parentWidget();
  if (strip == nullptr ||
      strip->objectName() != QLatin1String("qhostty-kde-tab-strip")) {
    return;
  }
  const char* value = nullptr;
  const bool bottom =
      config != nullptr &&
      ghostty_config_get(config, static_cast<void*>(&value),
                         "gtk-tabs-location", std::strlen("gtk-tabs-location")) &&
      value != nullptr && std::strcmp(value, "bottom") == 0;

  // The tabs' rounded edge faces the terminals.
  tabBar->setShape(bottom ? QTabBar::RoundedSouth : QTabBar::RoundedNorth);

  QWidget* parent = strip->parentWidget();
  auto* box = parent != nullptr ? qobject_cast<QBoxLayout*>(parent->layout())
                                : nullptr;
  if (box == nullptr || box->indexOf(strip) < 0) {
    return;
  }
  const int wanted = bottom ? box->count() - 1 : 0;
  if (box->indexOf(strip) != wanted) {
    box->removeWidget(strip);
    box->insertWidget(bottom ? -1 : 0, strip);
  }
}

void extendTabMenu(QMenu* menu, TabMenuContext context) {
  if (menu->actions().isEmpty() || context.tab == nullptr) {
    return;
  }
  // The frontend's own entries stay; Konsole's go around them.
  QAction* frontendFirst = menu->actions().first();

  QMenu scratch;
  const auto runner = [context](const QString& binding) {
    return [context, binding]() { context.runBinding(binding); };
  };

  QAction* splitRight =
      addEntry(&scratch, i18n("Split Left/Right"),
               QStringLiteral("view-split-left-right"),
               QStringLiteral("new_split:right"));
  QObject::connect(splitRight, &QAction::triggered, menu,
                   runner(QStringLiteral("new_split:right")));
  QAction* splitDown = addEntry(&scratch, i18n("Split Top/Bottom"),
                                QStringLiteral("view-split-top-bottom"),
                                QStringLiteral("new_split:down"));
  QObject::connect(splitDown, &QAction::triggered, menu,
                   runner(QStringLiteral("new_split:down")));
  scratch.addSeparator();

  QAction* rename = addEntry(&scratch, i18n("Rename Session…"),
                             QStringLiteral("edit-rename"),
                             QStringLiteral("prompt_tab_title"));
  QObject::connect(rename, &QAction::triggered, menu,
                   runner(QStringLiteral("prompt_tab_title")));

  QAction* prevent = addEntry(&scratch, i18n("Prevent Closing"),
                              QStringLiteral("object-locked"), QString());
  prevent->setCheckable(true);
  prevent->setChecked(context.tab->property(preventClosingProperty).toBool());
  QObject::connect(prevent, &QAction::toggled, menu, [context](bool on) {
    context.tab->setProperty(preventClosingProperty, on);
    updateTabIcon(context.tabBar, context.index, context.tab);
  });

  QAction* activity = addEntry(&scratch, i18n("Monitor for Activity"),
                               QStringLiteral("dialog-information"), QString());
  activity->setObjectName(QStringLiteral("qhostty-kde-monitor-activity"));
  activity->setCheckable(true);
  activity->setChecked(context.tab->property(monitorActivityProperty).toBool());
  QObject::connect(activity, &QAction::toggled, menu, [context](bool on) {
    setMonitorActivity(context.tabBar, context.index, context.tab, on);
  });
  QAction* silence = addEntry(&scratch, i18n("Monitor for Silence"),
                              QStringLiteral("user-idle"), QString());
  silence->setObjectName(QStringLiteral("qhostty-kde-monitor-silence"));
  silence->setCheckable(true);
  silence->setChecked(context.tab->property(monitorSilenceProperty).toBool());
  QObject::connect(silence, &QAction::toggled, menu, [context](bool on) {
    setMonitorSilence(context.tabBar, context.index, context.tab, on);
  });
  if (context.mouseTracking) {
    // The terminal swallows right clicks while a program tracks the mouse, so
    // this cannot live on its context menu.
    QAction* tracking = addEntry(&scratch, i18n("Allow Mouse Tracking"),
                                 QStringLiteral("input-mouse"),
                                 QStringLiteral("toggle_mouse_reporting"));
    tracking->setObjectName(QStringLiteral("qhostty-kde-mouse-tracking"));
    tracking->setCheckable(true);
    tracking->setChecked(context.mouseTracking());
    QObject::connect(tracking, &QAction::triggered, menu,
                     runner(QStringLiteral("toggle_mouse_reporting")));
  }
  scratch.addSeparator();

  const int count = context.tabBar->count();
  QAction* moveLeft = addEntry(&scratch, i18n("Move Session Left"),
                               QStringLiteral("go-previous"),
                               QStringLiteral("move_tab:-1"));
  moveLeft->setEnabled(context.index > 0);
  QObject::connect(moveLeft, &QAction::triggered, menu, [context]() {
    context.tabBar->moveTab(context.index, context.index - 1);
  });
  QAction* moveRight = addEntry(&scratch, i18n("Move Session Right"),
                                QStringLiteral("go-next"),
                                QStringLiteral("move_tab:1"));
  moveRight->setEnabled(context.index + 1 < count);
  QObject::connect(moveRight, &QAction::triggered, menu, [context]() {
    context.tabBar->moveTab(context.index, context.index + 1);
  });

  // Entries after the frontend's "Detach Tab".
  QMenu after;
  after.addSeparator();
  QAction* closeTerminal = addEntry(&after, i18n("Close Active Terminal"),
                                    QStringLiteral("window-close"),
                                    QStringLiteral("close_surface"));
  QObject::connect(closeTerminal, &QAction::triggered, menu,
                   runner(QStringLiteral("close_surface")));
  QAction* closeSession = addEntry(&after, i18n("Close Session"),
                                   QStringLiteral("tab-close"),
                                   QStringLiteral("close_tab"));
  QObject::connect(closeSession, &QAction::triggered, menu,
                   [closeTab = context.closeTab]() { closeTab(); });

  const QList<QAction*> before = scratch.actions();
  for (QAction* action : before) {
    scratch.removeAction(action);
    action->setParent(menu);
    menu->insertAction(frontendFirst, action);
  }
  const QList<QAction*> tail = after.actions();
  for (QAction* action : tail) {
    after.removeAction(action);
    action->setParent(menu);
    menu->addAction(action);
  }

  prepareShortcutHints(menu);
  if (ghostty_config_t current = context.config ? context.config() : nullptr) {
    showShortcutHints(menu, current);
  }
}

bool closePrevented(const QWidget* widget) {
  for (; widget != nullptr; widget = widget->parentWidget()) {
    if (widget->property(preventClosingProperty).toBool()) {
      QToolTip::showText(QCursor::pos(),
                         i18n("This tab is protected. Turn off Prevent "
                              "Closing to close it."));
      return true;
    }
  }
  return false;
}

void allowClose(QWidget* tab) {
  tab->setProperty(preventClosingProperty, false);
}

}  // namespace qhosttykde

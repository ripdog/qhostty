#include "ContextMenuEntries.h"
#include "KdeHooks.h"
#include "ShortcutHints.h"

#include <KIconTheme>

#include <QAction>
#include <QHash>
#include <QIcon>
#include <QMenu>

#include <utility>

namespace qhosttykde {

namespace {

// Freedesktop icon names, resolved by the active theme (Breeze on Plasma).
const QHash<QString, QString>& bindingIcons() {
  static const QHash<QString, QString> icons = {
      {QStringLiteral("copy_to_clipboard"), QStringLiteral("edit-copy")},
      {QStringLiteral("paste_from_clipboard"), QStringLiteral("edit-paste")},
      {QStringLiteral("clear_screen"), QStringLiteral("edit-clear-all")},
      {QStringLiteral("reset"), QStringLiteral("view-refresh")},
      {QStringLiteral("prompt_surface_title"), QStringLiteral("edit-rename")},
      {QStringLiteral("prompt_tab_title"), QStringLiteral("edit-rename")},
      {QStringLiteral("new_split:up"), QStringLiteral("view-split-top-bottom")},
      {QStringLiteral("new_split:down"),
       QStringLiteral("view-split-top-bottom")},
      {QStringLiteral("new_split:left"),
       QStringLiteral("view-split-left-right")},
      {QStringLiteral("new_split:right"),
       QStringLiteral("view-split-left-right")},
      {QStringLiteral("close_surface"), QStringLiteral("window-close")},
      {QStringLiteral("new_tab"), QStringLiteral("tab-new")},
      {QStringLiteral("close_tab"), QStringLiteral("tab-close")},
      {QStringLiteral("new_window"), QStringLiteral("window-new")},
      {QStringLiteral("close_window"), QStringLiteral("window-close")},
      {QStringLiteral("open_config"), QStringLiteral("configure")},
      {QStringLiteral("reload_config"), QStringLiteral("view-refresh")},
  };
  return icons;
}

// Entries that are not binding actions, found by object name.
const QHash<QString, QString>& objectIcons() {
  static const QHash<QString, QString> icons = {
      {QStringLiteral("qhostty-notify-next-command"),
       QStringLiteral("notifications")},
      {QStringLiteral("qhostty-context-split-menu"),
       QStringLiteral("view-split-left-right")},
      {QStringLiteral("qhostty-context-tab-menu"), QStringLiteral("tab-new")},
      {QStringLiteral("qhostty-context-window-menu"),
       QStringLiteral("window-new")},
      {QStringLiteral("qhostty-context-config-menu"),
       QStringLiteral("configure")},
  };
  return icons;
}

QString iconName(const QAction* action) {
  const QString binding = bindingOf(action);
  if (!binding.isEmpty() && bindingIcons().contains(binding)) {
    return bindingIcons().value(binding);
  }
  const QObject* object = action->menu() != nullptr
                              ? static_cast<const QObject*>(action->menu())
                              : action;
  return objectIcons().value(object->objectName());
}

void decorate(QMenu* menu) {
  for (QAction* action : menu->actions()) {
    const QString name = iconName(action);
    if (!name.isEmpty()) {
      action->setIcon(QIcon::fromTheme(name));
    }
    if (action->menu() != nullptr) {
      decorate(action->menu());
    }
  }
}

}  // namespace

void decorateContextMenu(QMenu* menu, ContextMenuContext context) {
  // Follow the desktop's icon theme, with a fallback when the platform theme
  // names none (non-Plasma sessions).
  KIconTheme::initTheme();

  const std::function<void()> refreshEntries =
      addContextMenuEntries(menu, context);
  decorate(menu);
  prepareShortcutHints(menu);
  QObject::connect(menu, &QMenu::aboutToShow, menu,
                   [menu, context = std::move(context), refreshEntries]() {
                     refreshEntries();
                     if (ghostty_config_t current = context.config()) {
                       showShortcutHints(menu, current);
                     }
                   });
}

}  // namespace qhosttykde

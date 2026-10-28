#include "ContextMenuEntries.h"
#include "KdeHooks.h"
#include "KeySequenceFromTrigger.h"

#include <KIconTheme>

#include <QAction>
#include <QHash>
#include <QIcon>
#include <QMenu>

#include <utility>

namespace qhosttykde {

namespace {

constexpr const char* baseTextProperty = "qhostty-base-text";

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

// The Ghostty action an entry runs: the frontend's entries keep it in data(),
// the entries added here in a property.
QString bindingOf(const QAction* action) {
  const QString binding = action->data().toString();
  return binding.isEmpty() ? action->property(bindingProperty).toString()
                           : binding;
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
    if (!bindingOf(action).isEmpty()) {
      action->setProperty(baseTextProperty, action->text());
    }
    if (action->menu() != nullptr) {
      decorate(action->menu());
    }
  }
}

// Text after a tab is shown as the shortcut, without registering a real
// shortcut: the terminal widget owns key handling, not the menu.
void refreshShortcuts(QMenu* menu, ghostty_config_t config) {
  for (QAction* action : menu->actions()) {
    const QVariant base = action->property(baseTextProperty);
    if (base.isValid()) {
      const QByteArray binding = bindingOf(action).toUtf8();
      const QKeySequence sequence = keySequenceFromTrigger(
          ghostty_config_trigger(config, binding.constData(),
                                 static_cast<uintptr_t>(binding.size())));
      action->setText(sequence.isEmpty()
                          ? base.toString()
                          : base.toString() + QLatin1Char('\t') +
                                sequence.toString(QKeySequence::NativeText));
    }
    if (action->menu() != nullptr) {
      refreshShortcuts(action->menu(), config);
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
  QObject::connect(menu, &QMenu::aboutToShow, menu,
                   [menu, context = std::move(context), refreshEntries]() {
                     refreshEntries();
                     if (ghostty_config_t current = context.config()) {
                       refreshShortcuts(menu, current);
                     }
                   });
}

}  // namespace qhosttykde

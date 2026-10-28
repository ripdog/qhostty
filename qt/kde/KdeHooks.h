#pragma once

// The only header the shared frontend includes from kde/. Each hook has a
// no-op fallback, so the frontend builds the same with or without KDE
// Frameworks and its call sites carry no #ifdefs.

#include <ghostty.h>

#include <QString>

#include <functional>

class QMenu;

namespace qhosttykde {

using ConfigGetter = std::function<ghostty_config_t()>;

// What the KDE additions need to know about the terminal that owns a menu.
struct ContextMenuContext {
  ConfigGetter config;
  std::function<void(const QString&)> runBinding;
  std::function<QString()> workingDirectory;
  std::function<bool()> readOnly;
};

#ifdef QHOSTTY_KDE
// Extends a terminal context menu the way Konsole's looks: entries for the
// working directory, search, scrollback and read-only mode, icons from the
// active icon theme, and the key bound to each entry's Ghostty action. The
// frontend's own entries are recognised by the binding action string in
// QAction::data().
void decorateContextMenu(QMenu* menu, ContextMenuContext context);
#else
inline void decorateContextMenu(QMenu*, ContextMenuContext) {}
#endif

}  // namespace qhosttykde

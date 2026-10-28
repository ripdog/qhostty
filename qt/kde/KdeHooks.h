#pragma once

// The only header the shared frontend includes from kde/. Each hook has a
// no-op fallback, so the frontend builds the same with or without KDE
// Frameworks and its call sites carry no #ifdefs.

#include <ghostty.h>

#include <functional>

class QMenu;

namespace qhosttykde {

using ConfigGetter = std::function<ghostty_config_t()>;

#ifdef QHOSTTY_KDE
// Gives the entries of a terminal context menu icons from the active icon
// theme and shows the key bound to each entry's Ghostty action. Entries are
// recognised by the binding action string in QAction::data().
void decorateContextMenu(QMenu* menu, ConfigGetter config);
#else
inline void decorateContextMenu(QMenu*, ConfigGetter) {}
#endif

}  // namespace qhosttykde

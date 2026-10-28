#pragma once

#include "KdeHooks.h"
#include "ShortcutHints.h"

class QMenu;

namespace qhosttykde {

// Inserts the entries after Paste and returns a function that brings their
// state (enabled, checked, the folder application list) up to date.
std::function<void()> addContextMenuEntries(QMenu* menu,
                                            const ContextMenuContext& context);

}  // namespace qhosttykde

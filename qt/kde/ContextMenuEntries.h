#pragma once

#include "KdeHooks.h"

class QMenu;

namespace qhosttykde {

// Property on an entry holding the Ghostty action whose key is shown beside
// it. The frontend's own entries use QAction::data() for the same purpose;
// these use a property so that data() still lists exactly what the frontend
// added.
inline constexpr const char* bindingProperty = "qhostty-kde-binding";

// Inserts the entries after Paste and returns a function that brings their
// state (enabled, checked, the folder application list) up to date.
std::function<void()> addContextMenuEntries(QMenu* menu,
                                            const ContextMenuContext& context);

}  // namespace qhosttykde

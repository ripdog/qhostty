#pragma once

#include <ghostty.h>

#include <QString>

class QAction;
class QMenu;

namespace qhosttykde {

// Property on an entry holding the Ghostty action whose key is shown beside
// it. The frontend's own entries use QAction::data() for the same purpose;
// entries added here use a property so that data() still lists exactly what
// the frontend added.
inline constexpr const char* bindingProperty = "qhostty-kde-binding";

// The Ghostty action an entry is bound to, or an empty string.
[[nodiscard]] QString bindingOf(const QAction* action);

// Records each bound entry's text so that hints can be added and replaced.
// Call once after the entries exist.
void prepareShortcutHints(QMenu* menu);

// Shows the key bound to each entry's action as the entry's shortcut text,
// without registering a real shortcut: the terminal widget owns key handling,
// not the menu. Safe to call repeatedly, so hints follow config reloads.
void showShortcutHints(QMenu* menu, ghostty_config_t config);

}  // namespace qhosttykde

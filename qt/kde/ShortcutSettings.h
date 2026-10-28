#pragma once

#include <ghostty.h>

#include <QKeySequence>
#include <QList>
#include <QString>
#include <QStringList>

namespace qhosttykde {

// An action the Shortcuts page lets the user bind.
struct ShortcutAction {
  QString action;  // as written after the `=` in a keybind line
  QString label;
  QString icon;
};

// One binding of an action: a single key combination, and whether it works
// when another window has focus.
struct Shortcut {
  QKeySequence sequence;
  bool global = false;

  bool operator==(const Shortcut& other) const {
    return sequence == other.sequence &&
           (global == other.global || sequence.isEmpty());
  }
};

struct ShortcutEdit {
  QString action;
  Shortcut base;  // what the configuration gives without the dialog's file
  Shortcut now;
};

[[nodiscard]] QList<ShortcutAction> shortcutActions();

// The file the Shortcuts page saves to, beside the settings file. Only the
// dialog writes it, and it is rewritten as a whole.
[[nodiscard]] QString shortcutsPath();

// A key combination in Ghostty's keybind spelling, such as "ctrl+shift+t",
// or an empty string when Ghostty has no name for the key.
[[nodiscard]] QString triggerString(const QKeySequence& sequence);

// What a configuration binds the action to.
[[nodiscard]] Shortcut currentShortcut(ghostty_config_t config,
                                       const QString& action);

// The configuration as it is without the dialog's shortcuts: the defaults,
// the user's files and the settings file.
[[nodiscard]] ghostty_config_t baseConfig();

// The keybind lines that turn each edit's base into its new binding.
[[nodiscard]] QStringList keybindLines(const QList<ShortcutEdit>& edits);

// Writes the lines, or removes the file when there are none.
bool saveShortcuts(const QStringList& lines, QString* error = nullptr);

}  // namespace qhosttykde

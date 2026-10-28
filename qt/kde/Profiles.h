#pragma once

#include "KdeHooks.h"

#include <QString>
#include <QStringList>

namespace qhosttykde {

// A profile is a named file of Ghostty settings, loaded after the user's
// config and the settings dialog's file. They live in a `profiles` directory
// beside the settings file (QHOSTTY_SETTINGS_FILE moves both).
[[nodiscard]] QString profilesDirectory();
[[nodiscard]] QString profilePath(const QString& name);
// The profiles that exist, sorted.
[[nodiscard]] QStringList profileNames();

// A name becomes a file name, so it cannot hold a path or start with a dot.
[[nodiscard]] bool validProfileName(const QString& name);

bool createProfile(const QString& name, QString* error = nullptr);
bool renameProfile(const QString& from,
                   const QString& to,
                   QString* error = nullptr);
bool removeProfile(const QString& name, QString* error = nullptr);

// Opens the profile editor, which saves to the profile's file and asks
// `context` to reload.
void showProfileEditor(QWidget* parent,
                       const QString& name,
                       const TabStripContext& context);

}  // namespace qhosttykde

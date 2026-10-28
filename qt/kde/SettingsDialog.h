#pragma once

#include "KdeHooks.h"

#include <QWidget>

namespace qhosttykde {

// Opens the settings dialog, or raises it if it is already open. It edits
// the settings file managed by ManagedSettings and asks the window to reload
// the configuration when it applies.
// `page` names a page to show first; only profilesPage is named so far.
void showSettingsDialog(QWidget* parent,
                        const TabStripContext& context,
                        const QString& page = {});

inline const QString profilesPage = QStringLiteral("profiles");

}  // namespace qhosttykde

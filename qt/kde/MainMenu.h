#pragma once

#include "KdeHooks.h"

class QMenu;
class QWidget;

namespace qhosttykde {

// Sets the application's KDE about data once. Its values match what the
// frontend already gives QCoreApplication, so nothing else changes.
void ensureAboutData();

// The window's main menu: Konsole's Help actions from KHelpMenu, Quick
// Options and Settings. The window it belongs to is found through `parent`.
QMenu* createMainMenu(QWidget* parent, const TabStripContext& context);

}  // namespace qhosttykde

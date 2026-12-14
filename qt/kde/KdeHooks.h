#pragma once

// The only header the shared frontend includes from kde/. Each hook has a
// no-op fallback, so the frontend builds the same with or without KDE
// Frameworks and its call sites carry no #ifdefs.

#include <ghostty.h>

#include <QByteArray>
#include <QString>
#include <QTabBar>

#include <functional>

class QMenu;
class QWidget;

namespace qhosttykde {

using ConfigGetter = std::function<ghostty_config_t()>;

// What the KDE additions need to know about the terminal that owns a menu.
struct ContextMenuContext {
  ConfigGetter config;
  std::function<void(const QString&)> runBinding;
  std::function<QString()> workingDirectory;
  std::function<bool()> readOnly;
  // The terminal's profile ("" for none), and a way to change it.
  std::function<QString()> currentProfile = {};
  std::function<void(const QString&)> switchProfile = {};
};

// What the tab strip needs from the window that owns it.
struct TabStripContext {
  ConfigGetter config;
  std::function<void()> newTab;
  // Runs a Ghostty binding action on the window's current terminal.
  std::function<void(const QString&)> runBinding;
  // Opens a tab with a profile's command, directory and settings.
  std::function<void(const QString&)> newTabWithProfile = {};
  // Pins the window open: while pinned, a drop-down window does not hide when
  // it loses focus. Unset leaves the pin button out of the strip.
  std::function<void(bool)> setPinned = {};
};

// What a tab's context menu needs to act on the tab it was opened on.
struct TabMenuContext {
  ConfigGetter config;
  QTabBar* tabBar = nullptr;
  int index = -1;
  // The tab's page, which carries per-tab state such as Prevent Closing.
  QWidget* tab = nullptr;
  // Runs a Ghostty binding action on the tab's active terminal.
  std::function<void(const QString&)> runBinding;
  // Closes the tab, as the window does for its own close button.
  std::function<void()> closeTab;
  // Whether the tab's active terminal reports the mouse to programs. Unset
  // hides the Allow Mouse Tracking entry.
  std::function<bool()> mouseTracking = {};
};

// What a profile asks for when a terminal starts. A live shell cannot change
// either, so these only matter for a new tab.
struct ProfileLaunch {
  QByteArray command;
  QByteArray workingDirectory;
};

// What the system tray icon needs from the application. It works without any
// window being open, so it cannot use a window's own bindings.
struct TrayContext {
  ConfigGetter config;
  std::function<void(const QString&)> runBinding;
  std::function<void()> newWindow;
};

// The kinds of desktop notification the frontend raises. Each has an entry in
// obake.notifyrc, so Plasma's settings page can configure it.
enum class NotificationEvent {
  Bell,
  CommandFinished,
  TerminalMessage,
  Activity,
  Silence
};

#ifdef QHOSTTY_KDE
// Raises a notification through KNotification. Returns false when the
// frontend should use its own fallback instead.
bool notify(NotificationEvent event, const QString& title, const QString& body);

// Puts an icon in the system tray: a click shows or hides the drop-down
// terminal, and its menu opens windows and settings. This is what shows that
// Obake is running while no window is open.
void installTrayIcon(TrayContext context);

// Shows or hides the tray icon to match the "show-tray-icon" option.
void refreshTrayIcon();

// Loads the defaults Obake prefers over Ghostty's own. Call before the
// user's files, so any of them can still change what it sets.
void loadKdeDefaults(ghostty_config_t config);

// Loads a profile's settings into a configuration that is being built. Call
// after loadManagedSettings, so a profile beats the dialog's own settings.
void loadProfile(ghostty_config_t config, const QString& name);

// The command and working directory a profile sets, for a new terminal.
ProfileLaunch profileLaunch(const QString& name);

// Loads the settings dialog's saved settings into a configuration that is
// being built. Call after the user's own files, so the dialog's choices win,
// and before command line arguments, which still win over both.
void loadManagedSettings(ghostty_config_t config);

// Extends a terminal context menu the way Konsole's looks: entries for the
// working directory, search, scrollback and read-only mode, icons from the
// active icon theme, and the key bound to each entry's Ghostty action. The
// frontend's own entries are recognised by the binding action string in
// QAction::data().
void decorateContextMenu(QMenu* menu, ContextMenuContext context);

// Returns the widget to lay out in place of the tab bar: the tab bar with a
// "new tab" button and the main menu button beside it. It is shown and hidden with the tab bar, so
// the window's own tab bar visibility rules still apply.
QWidget* wrapTabBar(QTabBar* tabBar, TabStripContext context);

// Puts the strip above or below the terminals, as the config's
// gtk-tabs-location says. Called whenever the config is applied; it does
// nothing until the strip is in a box layout.
void applyTabBarLocation(QTabBar* tabBar, ghostty_config_t config);

// Shows the strip's pin button while the window hides itself on focus loss,
// and hides it otherwise, when there is nothing for it to stop.
void showPinButton(QTabBar* tabBar, bool visible);

// Adds Konsole's session entries to the menu of one tab. The menu already
// holds the frontend's entries; these go around them.
void extendTabMenu(QMenu* menu, TabMenuContext context);

// Prevent Closing: whether the user may close this widget's tab, or the
// terminals in it, by hand. A shell that exits on its own is not prevented;
// the window calls allowClose for that before closing the tab.
bool closePrevented(const QWidget* widget);
// The tab property that holds the flag.
inline constexpr const char* preventClosingProperty =
    "qhostty-kde-prevent-closing";
void allowClose(QWidget* tab);

// A terminal produced output. Tabs being monitored for activity or silence
// react; everything else ignores it.
void terminalOutput(QWidget* terminal);
#else
inline bool notify(NotificationEvent, const QString&, const QString&) {
  return false;
}
inline void installTrayIcon(TrayContext) {}
inline void refreshTrayIcon() {}
inline void loadKdeDefaults(ghostty_config_t) {}
inline void loadManagedSettings(ghostty_config_t) {}
inline void loadProfile(ghostty_config_t, const QString&) {}
inline ProfileLaunch profileLaunch(const QString&) { return {}; }
inline void decorateContextMenu(QMenu*, ContextMenuContext) {}
inline QWidget* wrapTabBar(QTabBar* tabBar, TabStripContext) {
  return tabBar;
}
inline void applyTabBarLocation(QTabBar*, ghostty_config_t) {}
inline void showPinButton(QTabBar*, bool) {}
inline void extendTabMenu(QMenu*, TabMenuContext) {}
inline bool closePrevented(const QWidget*) { return false; }
inline void allowClose(QWidget*) {}
inline void terminalOutput(QWidget*) {}
#endif

}  // namespace qhosttykde

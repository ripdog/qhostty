# A KDE interface for Qhostty-KDE

This is the design brief for making the Qhostty-KDE fork feel like a KDE
application. The reference is **Konsole's menus and settings, with a
Quake-style drop-down as one way to show the window**. The screenshots below
come from [Yakuake](https://apps.kde.org/yakuake/), which is Konsole's menus
in a drop-down shell. Yakuake is a source of screenshots, not a target: the
drop-down is not special-cased in this design (see "Principles").

Statements about libraries and Ghostty actions come from reading the code and
the installed KDE Frameworks. Where something has not been verified, it says
so. Progress is tracked in the "Plan" section.

## Principles

1. **Use the KDE libraries, not imitations of them.** Where a KDE Framework
   provides the behaviour (`KIconTheme`, `KXmlGui`, `KConfigDialog`,
   `KNotification`, `KIO`, `KService`, `KGlobalAccel`), call it. Approximating
   KDE behaviour with plain Qt widgets is a last resort, used only when no
   framework covers the case. Konsole's own `konsolepart` is not usable, but
   the small libraries beneath it are.
2. **Keep the diff against Qhostty small.** This fork sits two merges from
   Ghostty (Ghostty, then Qhostty, then this fork). Everything this fork adds
   lives in new files under `qt/kde/`, and the shared frontend gets a call to
   a hook declared in `qt/kde/KdeHooks.h`, not an edit to its logic. Each
   hook has a no-op fallback so call sites carry no `#ifdef`. A change that
   cannot be made as a hook is a change to propose upstream or to keep small.
3. **No drop-down mechanics in the UI layer.** The window, the tab strip and
   the menus are the same whether the window is a normal window or a
   drop-down. Drop-down behaviour (position, size, screen, autohide) stays
   behind the existing Ghostty config keys and the existing `QuickTerminal`.
   The settings dialog will edit those keys like any others. Whether they
   work well enough in practice has not been tested.

## Goals

1. **More icons and colour.** Menus and the tab strip should use the system
   icon theme and the active colour scheme, not plain text.
2. **A graphical configuration UI.** Common settings should not require
   hand-editing the Ghostty config file.
3. **More one- and two-click actions.** Frequent actions should be reachable
   from the tab strip, the main menu or a context menu without a keyboard
   shortcut or a trip to a config file.
4. **Deeper KDE integration.** Use the KDE frameworks for the things users
   already know: the Help menu, the shortcuts dialog, notification settings,
   "Open With", and file-manager actions.

## What the reference shows

Five screenshots set the target.

**Main menu.** Grouped under headings ("Quick Options", "Settings"), with an
icon on nearly every entry and the shortcut shown on the right:

- Help: What's This?, Report Bug…, About Yakuake, About KDE
- Quick Options: Full Screen Mode (toggle), Keep window open when it loses
  focus (toggle), and Screen, Width and Height submenus. These three are
  Yakuake's drop-down options. Konsole has no equivalent, so they are shown
  only as config-key edits (see the feature map).
- Settings: Manage Profiles…, Configure Keyboard Shortcuts…, Configure
  Notifications…, Configure Yakuake…
- Quit

**Main window.** A tab strip with a `+` button at the left, a highlighted
active tab, and a close button at the right. Terminal tabs are plain
"Shell", "Shell No. 2" and so on.

**Tab context menu.** Split Left/Right and Top/Bottom, Edit Current Profile…,
Rename Session…, Prevent Closing (toggle), Disable Keyboard Input ▸, Monitor
for Activity ▸, Monitor for Silence ▸, Move Session Left/Right, Close Active
Terminal, Close Session.

**In-terminal context menu.** Paste, Open File Manager, Open Folder With ▸
(a list of installed applications that can open a folder, then "Other
Application…"), Set Encoding ▸, Find…, Scrollback ▸, Read-Only (toggle),
Allow Mouse Tracking (toggle), Switch Profile ▸, Edit Current Profile…,
Close Session.

**Ghostty's own menu, for comparison.** Copy, Paste, Notify on Next Command
Finish, Clear, Reset, then Split ▸, Tab ▸, Window ▸, Config ▸. No icons, no
shortcuts shown, and the interesting actions are one submenu deeper.

## Where Qhostty is today

- The terminal context menu is a straight port of Ghostty's GTK menu
  (`TerminalWidget::setupContextMenu`). It has no icons and does not show
  shortcuts.
- There is no main menu. Tabs use `QTabBar` plus a few context actions.
- Quick-terminal behaviour (position, size, screen, autohide, animation) is
  configured only through Ghostty config keys. The drop-down window itself
  works (`QuickTerminal`, with LayerShellQt on Wayland).
- There is no settings UI. Everything is a hand-edited Ghostty config file.
- Qhostty uses KDE Frameworks for LayerShellQt, KF6WindowSystem and
  KF6GlobalAccel only, and all three are optional.

## Feature map

"Ghostty has it" means a binding action or config key exists in this tree.
Anything else needs Qhostty-side code, which goes under `qt/kde/`.

| Reference feature | Qhostty today | Approach |
| --- | --- | --- |
| Icons on menu entries | **done for the terminal context menu** (`qt/kde/ContextMenuDecoration.cpp`) | `KIconTheme::initTheme()` plus `QIcon::fromTheme` with freedesktop names (`edit-copy`, `edit-paste`, `edit-find`, `view-split-left-right`, `view-split-top-bottom`, `tab-new`, `tab-close`, `window-close`, `configure`, `configure-shortcuts`, `configure-notifications`, `help-about`, `application-exit`, `view-fullscreen`, `folder-open`). Colour comes from the Breeze icon theme and the active colour scheme. |
| Shortcut shown beside each entry | **done for the terminal context menu** | Ask Ghostty for the trigger bound to each action (`ghostty_config_trigger`), convert it with `keySequenceFromTrigger`, and show it as tab-separated text so no real Qt shortcut competes with the terminal. Refreshed each time the menu opens, so it follows config reloads. |
| `+` button on the tab strip | **done** (`qt/kde/TabStrip.cpp`) | A `QToolButton` left of the tab bar, with the bound key in its tooltip. It runs the window's own new-tab action, so the working directory is inherited as for the keybind. A long-press or arrow can open a profile menu once profiles exist. |
| Tab: Split Left/Right, Top/Bottom | **done** | `new_split:right` and `new_split:down` on the tab's active terminal. |
| Tab: Rename Session | **done** | `prompt_tab_title`. |
| Tab: Move Session Left/Right | **done** | `QTabBar::moveTab`. Disabled at the ends, where Ghostty's `move_tab` would wrap around. |
| Tab: Close Active Terminal / Close Session | **done** | `close_surface`, and the window's own tab close (which honours Prevent Closing). |
| Tab: Prevent Closing | **done** | A flag on the tab, shown as a lock icon. See "Prevent Closing" below. |
| Tab: Disable Keyboard Input | Ghostty has a read-only toggle (`toggle_readonly`) | Offer per terminal. A submenu is only needed if "this terminal" and "all terminals" are both wanted. |
| Tab: Monitor for Activity / Silence | **done** (`qt/kde/TabMonitor.cpp`; needs a core action) | Two checkable entries on the tab menu. See "Activity and silence monitoring". |
| Terminal: Find… | **done** (`start_search`) | Entry with icon and shortcut. |
| Terminal: Scrollback ▸ | **done** | Submenu: Scroll to Top, Scroll to Bottom, Previous/Next Prompt. Clear stays in the frontend's own menu. |
| Terminal: Read-Only | **done** (`toggle_readonly`) | Checkable entry. The check mark follows the terminal's read-only state each time the menu opens. |
| Terminal: Allow Mouse Tracking | **done** (needs a core action) | Checkable entry running `toggle_mouse_reporting`. The core now reports the new state as a `mouse_reporting` action, which the terminal keeps; a config reload puts it back to the `mouse-reporting` value, as it does in the core. GTK ignores the action. |
| Terminal: Set Encoding ▸ | not applicable | Ghostty is UTF-8 only. Omit. |
| Terminal: Open File Manager | **done** | `KIO::OpenUrlJob` for `inode/directory` on the working directory. Disabled when the working directory is unknown. |
| Terminal: Open Folder With ▸ | **done** | `KApplicationTrader` for `inode/directory` handlers, launched with `KIO::ApplicationLauncherJob`. "Other Application…" uses `KOpenWithDialog`. The list is built when the submenu opens. |
| Main menu with Help section | **done** (`qt/kde/MainMenu.cpp`) | A button at the right end of the tab strip. `KHelpMenu` (KF6XmlGui) supplies Report Bug…, About Qhostty and About KDE (What's This? is left out: nothing in the application uses it), from a `KAboutData` whose values match what `main.cpp` already sets. Report Bug goes to the fork's issue tracker, which needs updating when the fork is renamed. |
| Quick Options: Full Screen | **done** | Checkable; the check mark follows the window's state each time the menu opens. |
| Quick Options: Keep open on focus loss | Ghostty has it (`quick-terminal-autohide`) | Checkable entry that edits the config (see below). |
| Quick Options: Screen, Width, Height | Ghostty has config keys (`quick-terminal-screen`, `quick-terminal-size`) | Submenus of preset values writing to the config. |
| Configure Keyboard Shortcuts… | **done as a page of the settings dialog** | Ghostty keybinds are text lines, so the page edits them rather than using `KShortcutsDialog`, which edits `QAction`s. See "Shortcuts". |
| Configure Notifications… | **done** (`qt/kde/Notifications.cpp`, `qt/kde/qhostty.notifyrc`) | `KNotification` events declared in `qhostty.notifyrc`: Bell (a sound, no popup), Command finished and Message from a program (popups). The main menu's entry opens `KNotifyConfigWidget`, and the same events appear on Plasma's notification settings page. See "Notifications" below. |
| Configure Qhostty… | **done** (`qt/kde/SettingsDialog.cpp`) | The graphical settings dialog described next, opened from the main menu with `KStandardAction::preferences`. |
| Manage / Edit / Switch Profile | **done** | Profiles are config files layered over the settings. See "Profiles". |

## Prevent Closing

Qhostty-side, as the core has no such concept. The flag is a property on the
tab's page widget, with a lock icon on the tab.

- **Blocked:** closing the tab with its close button, "Close Session", the
  `close_tab` binding, and closing a terminal by hand (`close_surface`),
  including the last one. A tooltip says why.
- **Not blocked:** a shell that exits on its own, so a finished shell never
  leaves a tab that cannot be closed. The frontend already tells these apart
  (`requestClose(processAlive)`).
- **Not blocked, and not verified against Konsole:** closing the whole
  window. Konsole's behaviour here has not been checked.
- "Close other tabs" skips protected tabs and shows the tooltip.

## The graphical settings dialog

*Done for the pages below.* The dialog is a `KPageDialog` with a sidebar, in
the style of other KDE settings windows. It is generated from a table
(`qt/kde/SettingsSchema.cpp`): each option has a key, label, tooltip and
widget kind, so adding an option is one entry.

| Page | Options |
| --- | --- |
| Appearance | font family (with a picker of the installed monospaced fonts, `KFontChooser`), font size, colour theme (with a searchable picker and colour preview), background opacity, cursor style, padding |
| Terminal | shell command, starting directory, scrollback lines, copy on select, hide pointer while typing, confirm before closing, new tabs inherit the directory |
| Window | show the tab bar (`always` gives the permanent strip of the reference), tab bar position (top or bottom), window decorations |
| Drop-down | edge, width and height (each a percentage, pixels, or fill the screen; the labels follow the edge), screen, animation, hide on focus loss, keyboard focus |

| Shortcuts | a key editor (`KKeySequenceWidget`) for the common actions, with a Global checkbox on each |
| Profiles | list of profiles with New, Edit, Rename and Delete (see "Profiles") |

A free-form keybind editor for actions not in the
Shortcuts table is not planned.

### Shortcuts

Ghostty binds keys with `keybind = trigger=action` lines. The Shortcuts page
shows the key bound to each listed action and lets the user record a new one.
Pressing Insert, with Global ticked, for "Show or Hide the Drop-down
Terminal" writes `keybind = global:insert=toggle_quick_terminal`, which the
existing KGlobalAccel support registers with the desktop.

- A drop-down terminal that only answers while a Qhostty window has focus is
  rarely wanted, so recording the first key on that row ticks Global for you.
  Without `global:` the key is an ordinary in-window binding.
- They are saved in `~/.config/qhostty/shortcuts.conf`, a file only the dialog
  writes and replaces as a whole on each Apply, so it never needs to merge
  with hand-written lines. It loads after `settings.conf`.
- A row is written only if it differs from the configuration without this
  file (the defaults, the user's files and `settings.conf`). Changing a
  binding also writes `keybind = old=unbind`, so the old key stops working.
- Defaults on this page means "no overrides": every row goes back to what
  the configuration gives without the dialog's file.
- Ghostty's C API does not report keys bound with its `performable` flag, so
  Paste and Find show None although their default keys work. Binding one
  here adds the new key and leaves the default in place.
- Two actions on one key are refused on Apply, as are keys Ghostty has no
  name for. The key spelling is checked by a test that loads each one into the
  Ghostty core and reads the binding back.

### Where the settings are saved

Ghostty's config is a plain text file that users also edit by hand, with
comments and unknown lines. A dialog that rewrites that file would destroy
hand-written content, so the dialog never touches it. It writes
`~/.config/qhostty/settings.conf` (`QHOSTTY_SETTINGS_FILE` overrides the
path, for tests) and Qhostty loads that file after the user's files and
before command line arguments. Dialog choices therefore win over the
hand-written file, and the dialog says so on every page.

Round-trip editing of the user's own file was the alternative. It is nicer to
use and more work to get right, so it stays a possible later change if the
override rule confuses users.

How the dialog behaves:

- **Initial values** come from the configuration in effect
  (`ghostty_config_get`), or from the managed file when it sets the key.
  Free-form options the C API cannot report (font family, theme, command,
  padding, sizes) start blank with an "Inherited" hint: blank means the
  dialog does not manage that option.
- **Apply** writes only what changed, and reloads the configuration with the
  `reload_config` binding. Emptying a text field removes its key. Comments
  and unknown lines already in the managed file are kept, and the file is
  written atomically.
- **Defaults** resets every field to Ghostty's built-in default and, on
  Apply, removes the keys from the managed file. An option the user's own
  config sets then goes back to that value.
- A value the dialog has no entry for (for example from a newer Ghostty) is
  shown as it is, so opening and applying the dialog never replaces it.
- A test loads every choice and range in the table through the Ghostty core
  and checks for diagnostics, so a renamed enum value in a core update fails
  a test instead of a user's config.

## Drop-down size on Wayland

A drop-down as wide as the screen is anchored to both side edges and left for
the compositor to size, instead of being given the screen's pixel width. The
compositor keeps panels clear, so the pixel width overhung onto the next
screen by the panel's width. Narrower sizes stay centred in the usable area.
The same applies to full-height drop-downs on the left and right edges. This is
a small change in `qt/src/QuickTerminal.cpp`, which is shared code.

`quick-terminal-size` holds a primary and a secondary size. On the top and
bottom edges the primary is the height; on the left and right it is the width.
A centred drop-down on a landscape screen takes the width first (default 800px)
and the height second (default 400px), as in Ghostty's macOS code, although the
config documentation says otherwise. The dialog's labels follow the edge.

## Notifications

The frontend raised three kinds of notification: the bell, a finished command
(`notify-on-command-finish`) and a program's own request (OSC 9 and 777).
They now go through a `notify` hook (`KdeHooks.h`, no-op fallback returning
`false`, after which the frontend sends its plain D-Bus notification or
beeps as before). `GhosttyApp::sendNotification` takes the event kind, and
`TerminalWidget::ringBell` replaces the two bare beeps.

`KNotification` drops an event its `.notifyrc` does not declare, so
`qhostty.notifyrc` has to be installed in a data directory
(`knotifications6/`, which `cmake --install` does). `notify` checks for the
file and returns `false` when it is missing, so a build run straight from the
build tree still beeps and shows plain notifications. For the full behaviour
from a build tree: `cmake --install build/qt --prefix ~/.local`.

## Staying resident

Ghostty quits when its last surface closes (`quit-after-last-window-closed`,
on by default on Linux), which made the application disappear when the only
window was closed. The KDE build defaults it to `false` (`loadKdeDefaults`), so
the process stays up with its tray icon and global drop-down key; the tray
menu and the main menu both have Quit. The user's own files can set it back.

`initial-window = false` is an existing Ghostty key. `main.cpp` now honours it,
so Qhostty can start with only the tray icon and the drop-down terminal. Both
keys are on the Window page of the settings dialog; `--initial-window=false`
works on the command line too. Without a tray host (no StatusNotifier
watcher) a windowless start is reachable only through the global key.

## Tab bar position

`gtk-tabs-location = top|bottom` is an existing Ghostty key, so the bottom tab
bar needs no new config. `applyTabBarLocation` (`qt/kde/TabStrip.cpp`, a hook
with a no-op fallback) moves the whole strip, buttons included, below the
terminals and turns the tabs' rounded edge to face them. `MainWindow::applyConfig`
calls it, so a config reload moves the strip live. The Window page has a "Tab
bar position" choice.

## The tray icon

*Done* (`qt/kde/TrayIcon.cpp`). A `KStatusNotifierItem` shows that Qhostty is
running even with no window open, which is how the drop-down is meant to be
used: the application keeps running and a global key brings the terminal down.
A click on the icon runs the same toggle as the key. The menu has Show or Hide
the Drop-down Terminal, New Window, Configure Qhostty… and Quit. It takes
callbacks from the application rather than a window's key bindings, so it works
with no window open.

The Window page has a "Show the tray icon" option. Ghostty has no key for it,
so it is kept in `frontend.conf` next to the settings file (same format, never
read by Ghostty), and the dialog applies it at once without a reload. Hiding
the icon leaves the drop-down shortcut as the way back to a closed window.

## Profiles

**Done** (`qt/kde/Profiles.cpp`, `ProfileDialog.cpp`). Ghostty has no profile
concept, and Yakuake's profiles come from Konsole. The mapping:

- A **profile** is a named set of Ghostty config lines stored in
  `profiles/<name>.conf`, next to the managed `settings.conf`
  (`~/.config/qhostty/profiles/`). Like the settings file, it is only ever
  written by the dialogs, one `key = value` line per option, and lines the
  user added by hand are kept.
- The config is layered: KDE defaults, the user's Ghostty config, the
  managed settings and shortcuts, **the profile**, then the command line.
  A profile therefore overrides the settings dialog, and the command line
  still overrides everything.
- The profile name is stored on the terminal (`qhosttyProfile` property).
  It is applied when the surface is created, again after every config
  reload (Ghostty pushes the app config to every surface on reload), and is
  inherited by splits.
- **Switch Profile** on the context menu applies a different profile to a
  live surface with `ghostty_surface_update_config`, which re-applies fonts,
  colours and opacity. "Default" removes the profile. **Edit Current
  Profile…** opens the profile editor and is disabled on the default.
- **Command and working directory** only matter when a shell starts, so
  they apply to **new tabs** made from the `+` button's drop-down menu
  (which also lists "Manage Profiles…"), not to a running shell. The
  profile editor offers command, working directory, font family and size,
  theme, background opacity and cursor style, each shown with the value it
  inherits.
- **Manage Profiles…** (main menu, and the `+` menu) opens the Profiles
  page of the settings dialog: New, Edit, Rename, Delete. These save at
  once, unlike the other pages, because each acts on a file.

Known limits: deleting a profile leaves terminals using it on the defaults
after the next reload; the profile editor does not cover every Ghostty
option, only the ones above (extra keys can be added to the file by hand).

## Activity and silence monitoring

**Done** (`qt/kde/TabMonitor.cpp`). Ghostty reported bells and finished
commands but nothing for "this terminal produced output", and the render
action is no substitute because the cursor blink redraws too. So this is the
one step that touches the core, by a small addition:

- A new surface message and apprt action, `output_activity` (no payload,
  `GHOSTTY_ACTION_OUTPUT_ACTIVITY` last in the action list). The termio
  thread sends it from `processOutputLocked` at most every 250 ms however
  much output arrives, and drops it if the mailbox is full, since it is only
  a hint. The GTK apprt ignores it.
- The tab menu has **Monitor for Activity** and **Monitor for Silence**, each
  a flag on the tab's page.
- **Activity**: output in a tab that is not the current one marks it (an
  icon and the link colour on its label) and raises the *Activity in a tab*
  notification. This happens once; the tab is only marked again after it has
  been shown.
- **Silence**: ten seconds without output marks a tab that is not current
  and raises *Silence in a tab*; on the current tab only the notification is
  raised. Output ends the silence and starts the count again. Switching it
  on starts counting at once, so a program that never writes still ends up
  reported.
- Both notifications are events in `qhostty.notifyrc`, so Plasma's settings
  page configures them. The lock icon of Prevent Closing wins over the
  markers while a tab is protected.

Limits: output includes the echo of what the user types, so a tab being
typed into is not "silent"; the silence time is fixed at ten seconds.

## Mouse wheel scrolling

*Done.* A wheel notch scrolls as many lines as the desktop's wheel setting
(`QApplication::wheelScrollLines()`, which Plasma fills from System Settings
and which is 3 unless changed), as Konsole does. `loadKdeDefaults` passes it
to Ghostty as `mouse-scroll-multiplier = discrete:N`, the lowest layer, so a
`mouse-scroll-multiplier` in the user's own config still wins. It is read each
time the config loads, so a reload picks up a changed system value.

The frontend also tells a notch from a touchpad. On some platforms a wheel
notch comes with a pixel delta, which made it count as a touchpad (precision)
scroll of under a line; a delta of 120 with no scroll phase is now always a
notch. `QT_LOGGING_RULES="qhostty.scroll.debug=true"` prints each wheel event
and how it was classified.

## One- and two-click design

A rule for judging any new UI: a common action is at most two clicks from
something always visible.

- **Always visible:** the tab strip. It carries `+` (new tab, with a profile
  menu), per-tab close buttons, and a main-menu button.
- **One click:** new tab, close tab, open main menu.
- **Two clicks:** split a terminal, rename a tab, open a folder in the file
  manager, toggle full screen, change drop-down size or screen, open
  settings.
- **Not required to be fast:** theme selection, keybind editing, profile
  management. These live in the settings dialog.

## KDE dependencies

Today every KDE framework is optional. This design makes several of them
valuable enough to want by default:

| Need | Framework |
| --- | --- |
| Help menu, About dialogs | KF6CoreAddons (`KAboutData`), KF6XmlGui (`KHelpMenu`, `KShortcutsDialog`) |
| Settings dialog | KF6ConfigWidgets (`KConfigDialog`) |
| Notifications and their settings page | KF6Notifications, KF6NotifyConfig |
| Open With, file-manager actions | KF6KIO, KF6Service |
| Icons | KF6IconThemes, KF6BreezeIcons |
| Translations | KF6I18n |
| Already used | LayerShellQt, KF6WindowSystem, KF6GlobalAccel |

All of these are present as CMake packages on the development machine.

**Decision:** a CMake option, `QHOSTTY_KDE`, on by default when the packages
are found (`qt/kde/Kde.cmake`). Without it, the frontend builds as
upstream Qhostty does, with plain Qt menus. The option also keeps this fork's
code out of the way when merging from Qhostty.

## Plan

In order, each step usable on its own:

1. **Icons and shortcuts in the terminal context menu.** *Done.* Settled how
   icons and trigger text are looked up. The shared diff is three lines in
   `TerminalWidget.cpp` and five in `CMakeLists.txt`; the rest is under
   `qt/kde/`.
2. **Terminal context menu to match the reference:** Find, Scrollback,
   Read-Only, Open File Manager, Open Folder With. *Done, except Allow Mouse
   Tracking*, which needs a core change (see "Open questions"). The shared
   diff is one hook call in `TerminalWidget.cpp`.
3. **Tab strip:** `+` button, close buttons, tab context menu (split
   entries, Rename, Move, Close), Prevent Closing. *Done.* Close buttons
   already existed. The shared diff is five hook calls in `MainWindow.cpp`
   and `TerminalWidget.cpp`.
4. **Main menu:** `KHelpMenu`, Quick Options, Settings entries, Quit. *Done
   for what exists today*: Help, Full Screen Mode, Command Palette, Open and
   Reload Configuration, Quit. The remaining entries arrive with the steps
   that implement them: the drop-down options, Configure Keyboard Shortcuts…
   with step 5 (Configure Qhostty…, done) and Configure Notifications… (done, step 6).
   One more hook argument in `MainWindow.cpp`.
5. **Settings dialog** with the managed config file. *Done* for the
   Appearance, Terminal, Window and Drop-down pages. The shared diff is one
   hook call in `GhosttyApp.cpp`.
6. **Notifications** through `KNotification` and an `.notifyrc`. *Done.*
7. **Profiles.** *Done.*
8. **Activity and silence monitoring.** *Done.*

Steps 1 to 4 need no change to the Ghostty core.

## Open questions

- **Keybind editor.** A table editor for Ghostty `keybind` lines, with
  conflict detection, is real work and is not required for the first
  settings dialog.
- **The strip is hidden with one tab.** The window hides the tab bar for a
  single tab under the default `window-show-tab-bar = auto`, and the `+`
  button goes with it. `window-show-tab-bar = always` gives the always-visible
  strip of the reference. The KDE build defaults to `always`, since the main
  menu lives on the strip (`loadKdeDefaults`, loaded before the user's files so
  any of them can set `auto` or `never` again). The Window page still offers
  all three.
- **Drop-down versus normal window.** Qhostty has both a normal window and a
  quick terminal. The tab strip and menus are shared (see "Principles"). Whether
  the drop-down gets its own menu button or reuses the window's needs a
  decision. The existing quick-terminal config keys have not been tested
  against this UI.

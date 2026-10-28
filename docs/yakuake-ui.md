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
| Tab: Monitor for Activity / Silence | no | Needs a signal from the core that output happened. Not verified. See "Open questions". |
| Terminal: Find… | **done** (`start_search`) | Entry with icon and shortcut. |
| Terminal: Scrollback ▸ | **done** | Submenu: Scroll to Top, Scroll to Bottom, Previous/Next Prompt. Clear stays in the frontend's own menu. |
| Terminal: Read-Only | **done** (`toggle_readonly`) | Checkable entry. The check mark follows the terminal's read-only state each time the menu opens. |
| Terminal: Allow Mouse Tracking | **not done** | Ghostty has `toggle_mouse_reporting`, but it changes the setting silently: no action reports the new state and the C API has no query. A check mark would go stale after a keybind toggle. Needs a small core change (emit an action, as `toggle_readonly` does). See "Open questions". |
| Terminal: Set Encoding ▸ | not applicable | Ghostty is UTF-8 only. Omit. |
| Terminal: Open File Manager | **done** | `KIO::OpenUrlJob` for `inode/directory` on the working directory. Disabled when the working directory is unknown. |
| Terminal: Open Folder With ▸ | **done** | `KApplicationTrader` for `inode/directory` handlers, launched with `KIO::ApplicationLauncherJob`. "Other Application…" uses `KOpenWithDialog`. The list is built when the submenu opens. |
| Main menu with Help section | **done** (`qt/kde/MainMenu.cpp`) | A button at the right end of the tab strip. `KHelpMenu` (KF6XmlGui) supplies What's This?, Report Bug…, About Qhostty and About KDE, from a `KAboutData` whose values match what `main.cpp` already sets. Report Bug goes to the fork's issue tracker, which needs updating when the fork is renamed. |
| Quick Options: Full Screen | **done** | Checkable; the check mark follows the window's state each time the menu opens. |
| Quick Options: Keep open on focus loss | Ghostty has it (`quick-terminal-autohide`) | Checkable entry that edits the config (see below). |
| Quick Options: Screen, Width, Height | Ghostty has config keys (`quick-terminal-screen`, `quick-terminal-size`) | Submenus of preset values writing to the config. |
| Configure Keyboard Shortcuts… | no | `KShortcutsDialog` for Qhostty's own actions and `KGlobalAccel` for the global one. Ghostty keybinds are text lines today. A table editor for them is a separate piece of work. |
| Configure Notifications… | desktop notifications go out as plain notifications | `KNotification` with an `.notifyrc` file, so the Plasma notification settings page can configure Qhostty events (bell, command finished, desktop notification). |
| Configure Qhostty… | no | The graphical settings dialog described next. |
| Manage / Edit / Switch Profile | no concept in Ghostty | See "Profiles". |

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

The dialog is a `KPageDialog` or `KConfigDialog` with a sidebar, in the style
of other KDE settings windows:

- **Appearance:** theme, font family and size, background opacity, cursor
  style, padding.
- **Terminal:** shell command, working directory, scrollback, copy on
  select, mouse behaviour.
- **Drop-down:** position, size, screen, animation duration, autohide,
  keyboard interactivity.
- **Shortcuts:** global toggle shortcut, and a table of Ghostty keybinds.
- **Notifications:** opens the KDE notification settings for Qhostty.
- **Profiles:** see below.

### Where the settings are saved

Ghostty's config is a plain text file that users also edit by hand, with
comments and unknown lines. A dialog that rewrites that file would destroy
hand-written content. Two ways to avoid it:

1. **A separate managed file.** The dialog writes
   `~/.config/qhostty/settings.conf` and Qhostty loads it after the user's
   file, so dialog choices win and the hand-written file is never rewritten.
   The cost is that hand-edits to a key the dialog also sets are overridden,
   and the dialog should say so.
2. **Round-trip editing of the user's file.** Parse enough to change a value
   in place and leave everything else alone. This is nicer to use and more
   work to get right.

**Recommendation:** start with option 1. It cannot lose user content and it
can be shipped early. Revisit option 2 if users find the override rule
confusing.

The dialog reads current values through `ghostty_config_get`, and a change
applies by reloading the configuration. Values that Ghostty applies live
(font size, colours, opacity) should take effect without a restart.

## Profiles

Ghostty has no profile concept, and Yakuake's profiles come from Konsole. A
workable mapping:

- A **profile** is a named set of Ghostty config lines stored in
  `~/.config/qhostty/profiles/<name>.conf`.
- A new tab or split starts from the base config plus the chosen profile.
  `ghostty_surface_update_config` lets a surface take a config other than
  the app's.
- **Switch Profile** on a running terminal re-applies a different profile
  to that surface. Anything a profile sets that only matters at start
  (command, working directory) would not change for a live shell, and the
  menu should not imply it does.
- **Edit Current Profile…** opens the settings dialog on that profile.

This is the biggest design decision in the document and has not been
prototyped. Whether the per-surface config path covers colours, fonts and
opacity needs checking before committing to it.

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
   and Configure Qhostty… with step 5, Configure Notifications… with step 6.
   One more hook argument in `MainWindow.cpp`.
5. **Settings dialog** with the managed config file.
6. **Notifications** through `KNotification` and an `.notifyrc`.
7. **Profiles.**
8. **Activity and silence monitoring.**

Steps 1 to 4 need no change to the Ghostty core.

## Open questions

- **Allow Mouse Tracking.** Needs Ghostty to report the toggle. Emitting an
  action from `toggle_mouse_reporting`, like `toggle_readonly`, is a small
  core change and a candidate to propose upstream. Until then the entry is
  omitted rather than shown with a check mark that can be wrong.
- **Activity and silence monitoring.** Ghostty reports bells and finished
  commands, but there is no action for "this terminal produced output".
  Using the render action is imprecise, since the cursor blink and other
  redraws also produce frames. This needs a core hook, or the feature is
  dropped.
- **Profiles and per-surface config.** Does `ghostty_surface_update_config`
  re-apply every setting a profile would plausibly change?
- **Keybind editor.** A table editor for Ghostty `keybind` lines, with
  conflict detection, is real work and is not required for the first
  settings dialog.
- **The strip is hidden with one tab.** The window hides the tab bar for a
  single tab under the default `window-show-tab-bar = auto`, and the `+`
  button goes with it. `window-show-tab-bar = always` gives the always-visible
  strip of the reference. The settings dialog should offer it, and the
  KDE build could default to it through the managed settings file.
- **Drop-down versus normal window.** Qhostty has both a normal window and a
  quick terminal. The tab strip and menus are shared (see "Principles"). Whether
  the drop-down gets its own menu button or reuses the window's needs a
  decision. The existing quick-terminal config keys have not been tested
  against this UI.

# A Yakuake-style KDE interface

This is the design brief for making Qhostty feel like a KDE application, with
[Yakuake](https://apps.kde.org/yakuake/) as the reference. It records what
the reference does, where Qhostty is today, and how to close the gap.

Nothing here is implemented yet. Statements about libraries and Ghostty
actions come from reading the code and the installed KDE Frameworks. Where
something has not been verified, it says so.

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
  focus (toggle), and Screen, Width and Height submenus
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
Anything else needs Qhostty-side code.

| Reference feature | Qhostty today | Approach |
| --- | --- | --- |
| Icons on menu entries | none | `QIcon::fromTheme` with freedesktop names (`edit-copy`, `edit-paste`, `edit-find`, `view-split-left-right`, `view-split-top-bottom`, `tab-new`, `tab-close`, `window-close`, `configure`, `configure-shortcuts`, `configure-notifications`, `help-about`, `application-exit`, `view-fullscreen`, `folder-open`). Colour comes from the Breeze icon theme and the active colour scheme. |
| Shortcut shown beside each entry | none | Ask Ghostty for the trigger bound to each action (`ghostty_config_trigger`) and show it as the action's shortcut text. |
| `+` button on the tab strip | none | `QToolButton` in the tab bar corner. A long-press or arrow opens a profile menu once profiles exist. |
| Tab: Split Left/Right, Top/Bottom | Ghostty has it (`new_split:*`) | Rename to match the reference, add icons. |
| Tab: Rename Session | Ghostty has it (`prompt_tab_title`) | Reuse. |
| Tab: Move Session Left/Right | Ghostty has it (`move_tab:-1`, `move_tab:1`) | Reuse. |
| Tab: Close Active Terminal / Close Session | Ghostty has it (`close_surface`, `close_tab`) | Reuse. |
| Tab: Prevent Closing | no | Qhostty-side flag per tab. Closing a protected tab asks for confirmation or is refused. |
| Tab: Disable Keyboard Input | Ghostty has a read-only toggle (`toggle_readonly`) | Offer per terminal. A submenu is only needed if "this terminal" and "all terminals" are both wanted. |
| Tab: Monitor for Activity / Silence | no | Needs a signal from the core that output happened. Not verified. See "Open questions". |
| Terminal: Find… | Ghostty has it (search overlay) | Add icon and shortcut. |
| Terminal: Scrollback ▸ | partial (`scroll_to_top`, `jump_to_prompt`, `clear_screen`) | A submenu: Scroll to Top, Scroll to Bottom, Previous/Next Prompt, Clear. |
| Terminal: Read-Only | Ghostty has it (`toggle_readonly`) | Checkable menu entry bound to the surface state. |
| Terminal: Allow Mouse Tracking | Ghostty has it (`toggle_mouse_reporting`) | Checkable menu entry. |
| Terminal: Set Encoding ▸ | not applicable | Ghostty is UTF-8 only. Omit. |
| Terminal: Open File Manager | no | `QDesktopServices::openUrl` on the working directory, or the default `inode/directory` handler through KIO. |
| Terminal: Open Folder With ▸ | no | `KApplicationTrader` for `inode/directory` handlers, launched with `KIO::ApplicationLauncherJob`. "Other Application…" uses `KOpenWithDialog`. |
| Main menu with Help section | none | `KHelpMenu` (KF6XmlGui) supplies What's This?, Report Bug… and About KDE. About Qhostty needs `KAboutData`. |
| Quick Options: Full Screen | Ghostty has it (`toggle_fullscreen`) | Checkable entry. |
| Quick Options: Keep open on focus loss | Ghostty has it (`quick-terminal-autohide`) | Checkable entry that edits the config (see below). |
| Quick Options: Screen, Width, Height | Ghostty has config keys (`quick-terminal-screen`, `quick-terminal-size`) | Submenus of preset values writing to the config. |
| Configure Keyboard Shortcuts… | no | `KShortcutsDialog` for Qhostty's own actions and `KGlobalAccel` for the global one. Ghostty keybinds are text lines today. A table editor for them is a separate piece of work. |
| Configure Notifications… | desktop notifications go out as plain notifications | `KNotification` with an `.notifyrc` file, so the Plasma notification settings page can configure Qhostty events (bell, command finished, desktop notification). |
| Configure Qhostty… | no | The graphical settings dialog described next. |
| Manage / Edit / Switch Profile | no concept in Ghostty | See "Profiles". |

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

**Recommendation:** add a CMake option, `QHOSTTY_KDE`, on by default when the
packages are found. Without it, Qhostty builds as it does today, with plain
Qt menus and no KDE-only features. That keeps the "does not depend on
anything from KDE" property the README currently advertises for people who
want it, while the default build gets the integrated UI.

## Plan

In order, each step usable on its own:

1. **Icons and shortcuts in the terminal context menu.** Cheap, visible, and
   settles how icons and trigger text are looked up.
2. **Terminal context menu to match the reference:** Find, Scrollback,
   Read-Only, Allow Mouse Tracking, Open File Manager, Open Folder With.
3. **Tab strip:** `+` button, close buttons, tab context menu (split
   entries, Rename, Move, Close), Prevent Closing.
4. **Main menu:** `KHelpMenu`, Quick Options, Settings entries, Quit.
5. **Settings dialog** with the managed config file.
6. **Notifications** through `KNotification` and an `.notifyrc`.
7. **Profiles.**
8. **Activity and silence monitoring.**

Steps 1 to 4 need no change to the Ghostty core.

## Open questions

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
- **Drop-down versus normal window.** Yakuake is always a drop-down.
  Qhostty has both a normal window and a quick terminal. The tab strip and
  menus should be shared. Whether the drop-down gets its own menu button or
  reuses the window's needs a decision.
- **How KDE-only to go.** The `QHOSTTY_KDE` option above is a
  recommendation, not a decision.

#include "SettingsSchema.h"

#include <KLocalizedString>

#include <cstring>

namespace qhosttykde {

namespace {

using Choice = Setting::Choice;

Setting boolean(const char* key, const QString& label, const QString& tip) {
  Setting setting;
  setting.key = QString::fromLatin1(key);
  setting.label = label;
  setting.tooltip = tip;
  setting.kind = Setting::Kind::Bool;
  setting.read = Setting::Read::Bool;
  return setting;
}

Setting localBoolean(const char* key,
                     const QString& label,
                     const QString& tip,
                     bool defaultValue) {
  Setting setting;
  setting.key = QString::fromLatin1(key);
  setting.label = label;
  setting.tooltip = tip;
  setting.kind = Setting::Kind::Bool;
  setting.local = true;
  setting.localDefault = defaultValue ? QStringLiteral("true")
                                      : QStringLiteral("false");
  return setting;
}

Setting choice(const char* key,
               const QString& label,
               const QString& tip,
               QList<Choice> choices) {
  Setting setting;
  setting.key = QString::fromLatin1(key);
  setting.label = label;
  setting.tooltip = tip;
  setting.kind = Setting::Kind::Choice;
  setting.read = Setting::Read::Enum;
  setting.choices = std::move(choices);
  return setting;
}

Setting text(const char* key,
             const QString& label,
             const QString& tip,
             const QString& placeholder) {
  Setting setting;
  setting.key = QString::fromLatin1(key);
  setting.label = label;
  setting.tooltip = tip;
  setting.kind = Setting::Kind::Text;
  setting.placeholder = placeholder;
  return setting;
}

Setting font(const char* key,
             const QString& label,
             const QString& tip,
             const QString& placeholder) {
  Setting setting = text(key, label, tip, placeholder);
  setting.kind = Setting::Kind::Font;
  return setting;
}

Setting theme(const char* key,
              const QString& label,
              const QString& tip,
              const QString& placeholder) {
  Setting setting = text(key, label, tip, placeholder);
  setting.kind = Setting::Kind::Theme;
  return setting;
}

Setting size(const char* key, const QString& label, const QString& tip) {
  Setting setting = text(key, label, tip, {});
  setting.kind = Setting::Kind::Size;
  setting.read = Setting::Read::Size;
  return setting;
}

Setting real(const char* key,
             const QString& label,
             const QString& tip,
             Setting::Read read,
             double minimum,
             double maximum,
             double step,
             int decimals,
             const QString& suffix = {}) {
  Setting setting;
  setting.key = QString::fromLatin1(key);
  setting.label = label;
  setting.tooltip = tip;
  setting.kind = Setting::Kind::Real;
  setting.read = read;
  setting.minimum = minimum;
  setting.maximum = maximum;
  setting.step = step;
  setting.decimals = decimals;
  setting.suffix = suffix;
  return setting;
}

}  // namespace

QList<SettingsPage> settingsPages() {
  QList<SettingsPage> pages;

  pages.append(
      {i18n("Appearance"),
       QStringLiteral("preferences-desktop-theme"),
       i18n("Appearance"),
       {
           font("font-family", i18n("Font family:"),
                i18n("The font used in the terminal. Leave empty to use the "
                     "default or the value from your Ghostty config."),
                i18n("Inherited")),
           real("font-size", i18n("Font size:"),
                i18n("The font size in points."), Setting::Read::Float, 6, 72,
                1, 1, i18n(" pt")),
           theme("theme", i18n("Color theme:"),
                i18n("The name of a Ghostty theme, such as \"Catppuccin "
                     "Mocha\". Use \"light:Name,dark:Name\" to follow the "
                     "desktop's light and dark mode."),
                i18n("Inherited")),
           real("background-opacity", i18n("Background opacity:"),
                i18n("How opaque the terminal background is. 1 is fully "
                     "opaque."),
                Setting::Read::Double, 0, 1, 0.05, 2),
           choice("cursor-style", i18n("Cursor style:"),
                  i18n("The shape of the cursor."),
                  {{QStringLiteral("block"), i18n("Block")},
                   {QStringLiteral("block_hollow"), i18n("Hollow block")},
                   {QStringLiteral("bar"), i18n("Bar")},
                   {QStringLiteral("underline"), i18n("Underline")}}),
           text("window-padding-x", i18n("Horizontal padding:"),
                i18n("Space between the window edge and the text, in "
                     "pixels."),
                i18n("Inherited")),
           text("window-padding-y", i18n("Vertical padding:"),
                i18n("Space between the window edge and the text, in "
                     "pixels."),
                i18n("Inherited")),
       }});

  pages.append(
      {i18n("Terminal"),
       QStringLiteral("utilities-terminal"),
       i18n("Terminal"),
       {
           text("command", i18n("Shell command:"),
                i18n("The program to run in new terminals. Leave empty to "
                     "use your login shell."),
                i18n("Inherited")),
           text("working-directory", i18n("Starting directory:"),
                i18n("Where new terminals start. \"home\" and \"inherit\" "
                     "are also accepted."),
                i18n("Inherited")),
           text("scrollback-limit-lines", i18n("Scrollback lines:"),
                i18n("How many lines of history to keep."),
                i18n("Inherited")),
           choice("copy-on-select", i18n("Copy on select:"),
                  i18n("Whether selecting text copies it automatically."),
                  {{QStringLiteral("none"), i18n("Never")},
                   {QStringLiteral("primary"), i18n("To the selection")},
                   {QStringLiteral("clipboard"), i18n("To the clipboard")},
                   {QStringLiteral("both"), i18n("To both")}}),
           boolean("mouse-hide-while-typing", i18n("Hide the mouse pointer "
                                                   "while typing"),
                   i18n("Hides the pointer over the terminal until it "
                        "moves.")),
           choice("confirm-close-surface", i18n("Confirm before closing:"),
                  i18n("When to ask before closing a terminal."),
                  {{QStringLiteral("false"), i18n("Never")},
                   {QStringLiteral("true"),
                    i18n("When a program is running")},
                   {QStringLiteral("always"), i18n("Always")}}),
           boolean("window-inherit-working-directory",
                   i18n("New tabs start in the current directory"),
                   i18n("New tabs and splits open in the directory of the "
                        "terminal they are created from.")),
       }});

  pages.append(
      {i18n("Window"),
       QStringLiteral("window"),
       i18n("Window"),
       {
           choice("window-show-tab-bar", i18n("Show the tab bar:"),
                  i18n("Whether the tab bar is shown."),
                  {{QStringLiteral("always"), i18n("Always")},
                   {QStringLiteral("auto"), i18n("When there are tabs")},
                   {QStringLiteral("never"), i18n("Never")}}),
           choice("gtk-tabs-location", i18n("Tab bar position:"),
                  i18n("Whether the tab bar is above or below the terminals."),
                  {{QStringLiteral("top"), i18n("Top")},
                   {QStringLiteral("bottom"), i18n("Bottom")}}),
           boolean("initial-window", i18n("Open a window at startup"),
                   i18n("Turn this off to start with only the tray icon and "
                        "the drop-down terminal. Takes effect the next time "
                        "Qhostty starts.")),
           localBoolean("show-tray-icon", i18n("Show the tray icon"),
                        i18n("The icon is how to get back to Qhostty when no "
                             "window is open. If it is hidden, use the "
                             "drop-down shortcut to do that."),
                        true),
           boolean("quit-after-last-window-closed",
                   i18n("Quit when the last window is closed"),
                   i18n("Otherwise Qhostty keeps running, and the tray icon "
                        "or the drop-down shortcut brings it back.")),
           choice("window-decoration", i18n("Window decorations:"),
                  i18n("Who draws the window's title bar and borders."),
                  {{QStringLiteral("auto"), i18n("Automatic")},
                   {QStringLiteral("client"), i18n("Application")},
                   {QStringLiteral("server"), i18n("Window manager")},
                   {QStringLiteral("none"), i18n("None")}}),
       }});

  pages.append(
      {i18n("Drop-down"),
       QStringLiteral("window-duplicate"),
       i18n("Drop-down Terminal"),
       {
           choice("quick-terminal-position", i18n("Edge:"),
                  i18n("Which screen edge the drop-down terminal slides "
                       "from."),
                  {{QStringLiteral("top"), i18n("Top")},
                   {QStringLiteral("bottom"), i18n("Bottom")},
                   {QStringLiteral("left"), i18n("Left")},
                   {QStringLiteral("right"), i18n("Right")},
                   {QStringLiteral("center"), i18n("Center")}}),
           size("quick-terminal-size", i18n("Size:"),
                i18n("How big the drop-down terminal is. Each dimension is "
                     "a percentage of the screen or a number of pixels. "
                     "Default fills the screen's width or height.")),
           choice("quick-terminal-screen", i18n("Screen:"),
                  i18n("Which screen the drop-down terminal appears on."),
                  {{QStringLiteral("main"), i18n("Main screen")},
                   {QStringLiteral("mouse"), i18n("Screen with the mouse")},
                   {QStringLiteral("macos-menu-bar"),
                    i18n("Screen with the menu bar")}}),
           real("quick-terminal-animation-duration", i18n("Animation:"),
                i18n("How long it takes to slide in, in seconds. 0 turns "
                     "the animation off."),
                Setting::Read::Double, 0, 5, 0.05, 2, i18n(" s")),
           boolean("quick-terminal-autohide",
                   i18n("Hide when it loses focus"),
                   i18n("Hides the drop-down terminal when another window "
                        "takes focus.")),
           choice("quick-terminal-keyboard-interactivity",
                  i18n("Keyboard focus:"),
                  i18n("How the drop-down terminal takes keyboard input."),
                  {{QStringLiteral("none"), i18n("Never")},
                   {QStringLiteral("on-demand"), i18n("When clicked")},
                   {QStringLiteral("exclusive"), i18n("Always")}}),
       }});

  return pages;
}

QList<Setting> profileSettings() {
  const QStringList keys = {
      QStringLiteral("command"),          QStringLiteral("working-directory"),
      QStringLiteral("font-family"),      QStringLiteral("font-size"),
      QStringLiteral("theme"),            QStringLiteral("background-opacity"),
      QStringLiteral("cursor-style"),
  };
  QList<Setting> settings;
  const QList<SettingsPage> pages = settingsPages();
  for (const QString& key : keys) {
    for (const SettingsPage& page : pages) {
      for (const Setting& setting : page.settings) {
        if (setting.key == key) {
          settings.append(setting);
        }
      }
    }
  }
  return settings;
}

std::optional<QString> readSetting(ghostty_config_t config,
                                   const Setting& setting) {
  if (config == nullptr || setting.read == Setting::Read::None) {
    return std::nullopt;
  }

  const QByteArray key = setting.key.toLatin1();
  switch (setting.read) {
    case Setting::Read::Bool: {
      bool value = false;
      if (!ghostty_config_get(config, &value, key.constData(), key.size())) {
        return std::nullopt;
      }
      return value ? QStringLiteral("true") : QStringLiteral("false");
    }
    case Setting::Read::Float: {
      float value = 0;
      if (!ghostty_config_get(config, &value, key.constData(), key.size())) {
        return std::nullopt;
      }
      return QString::number(value, 'g', 6);
    }
    case Setting::Read::Double: {
      double value = 0;
      if (!ghostty_config_get(config, &value, key.constData(), key.size())) {
        return std::nullopt;
      }
      return QString::number(value, 'g', 6);
    }
    case Setting::Read::Enum: {
      const char* value = nullptr;
      if (!ghostty_config_get(config, &value, key.constData(), key.size()) ||
          value == nullptr) {
        return std::nullopt;
      }
      return QString::fromUtf8(value);
    }
    case Setting::Read::Size: {
      ghostty_config_quick_terminal_size_s value = {};
      if (!ghostty_config_get(config, &value, key.constData(), key.size())) {
        return std::nullopt;
      }
      const auto spell = [](const ghostty_quick_terminal_size_s& axis) {
        switch (axis.tag) {
          case GHOSTTY_QUICK_TERMINAL_SIZE_PERCENTAGE:
            return QString::number(axis.value.percentage, 'g', 6) +
                   QLatin1Char('%');
          case GHOSTTY_QUICK_TERMINAL_SIZE_PIXELS:
            return QString::number(axis.value.pixels) + QStringLiteral("px");
          case GHOSTTY_QUICK_TERMINAL_SIZE_NONE:
            break;
        }
        return QString();
      };
      const QString primary = spell(value.primary);
      const QString secondary = spell(value.secondary);
      return secondary.isEmpty() ? primary : primary + QLatin1Char(',') + secondary;
    }
    case Setting::Read::None:
      break;
  }
  return std::nullopt;
}

}  // namespace qhosttykde

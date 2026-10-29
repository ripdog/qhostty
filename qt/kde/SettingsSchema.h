#pragma once

#include <ghostty.h>

#include <QList>
#include <QString>

#include <optional>

namespace qhosttykde {

// One Ghostty option the settings dialog edits. The dialog is generated from
// these, so adding an option is a table entry.
struct Setting {
  // Font and Theme are Text with a button that picks an installed monospaced
  // family or a Ghostty colour theme. Size is the drop-down terminal's pair of
  // sizes, each a percentage or pixels.
  enum class Kind { Bool, Choice, Real, Text, Font, Theme, Size };
  // How ghostty_config_get reports the option. Options it cannot report
  // (free-form text, structs) are None and start blank.
  enum class Read { None, Bool, Float, Double, Enum, Size };

  struct Choice {
    QString value;
    QString label;
  };

  QString key;
  QString label;
  QString tooltip;
  Kind kind = Kind::Text;
  Read read = Read::None;
  QList<Choice> choices;
  double minimum = 0;
  double maximum = 0;
  double step = 1;
  int decimals = 0;
  QString suffix;
  QString placeholder;
  // Kept in the frontend's own file, not in Ghostty's config, for options
  // Ghostty has no key for. localDefault is the value when it has none.
  bool local = false;
  QString localDefault;
};

struct SettingsPage {
  QString name;
  QString icon;
  QString header;
  QList<Setting> settings;
};

[[nodiscard]] QList<SettingsPage> settingsPages();

// The options a profile can set: the ones that describe one terminal, not the
// window around it.
[[nodiscard]] QList<Setting> profileSettings();

// The option's value in a configuration, in the `key = value` spelling.
[[nodiscard]] std::optional<QString> readSetting(ghostty_config_t config,
                                                 const Setting& setting);

}  // namespace qhosttykde

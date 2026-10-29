#pragma once

#include <ghostty.h>

#include <QByteArray>
#include <QString>
#include <QStringList>

namespace qhosttykde {

// The file the settings dialog saves to, in Ghostty's `key = value` format.
// It is loaded after the user's own Ghostty config, so the dialog's choices
// win, and the user's file is never rewritten. QHOSTTY_SETTINGS_FILE
// overrides the location.
class ManagedSettings {
 public:
  [[nodiscard]] static QString defaultPath();

  explicit ManagedSettings(QString path = defaultPath());

  // Reads the file. A missing file is an empty set of settings.
  void load();

  [[nodiscard]] QString path() const { return m_path; }
  [[nodiscard]] bool contains(const QString& key) const;
  // The last value set for the key, without surrounding quotes.
  [[nodiscard]] QString value(const QString& key) const;
  void set(const QString& key, const QString& value);
  void remove(const QString& key);

  // Writes the file in one step. Comments and lines this class does not
  // understand are kept, so a hand edit survives a save.
  bool save(QString* error = nullptr) const;

 private:
  QString m_path;
  QStringList m_lines;
};

// The frontend's own options, for what Ghostty has no key for. Same format
// as the settings file, but Ghostty never reads it.
QString localSettingsPath();
bool localSettingEnabled(const QString& key, bool defaultValue);

// Copies the settings of the old Qhostty directory to the new one, if the new
// one does not exist yet. loadKdeDefaults does this before anything is read.
void migrateLegacyConfig();

// The config lines loadKdeDefaults applies, for tests.
QByteArray kdeDefaultsText();

// Loads the settings file into a configuration, if there is one.
void loadSettingsFile(ghostty_config_t config);

}  // namespace qhosttykde

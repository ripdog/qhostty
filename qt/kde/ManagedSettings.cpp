#include "ManagedSettings.h"

#include "KdeHooks.h"
#include "ShortcutSettings.h"

#include <QApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QStandardPaths>
#include <QTemporaryFile>

#include <algorithm>

namespace qhosttykde {

namespace {

// The key of a `key = value` line, or an empty string for anything else.
QString keyOf(const QString& line) {
  const QString trimmed = line.trimmed();
  if (trimmed.isEmpty() || trimmed.startsWith(QLatin1Char('#'))) {
    return {};
  }
  const qsizetype equals = trimmed.indexOf(QLatin1Char('='));
  return equals < 0 ? QString() : trimmed.left(equals).trimmed();
}

QString valueOf(const QString& line) {
  QString value = line.section(QLatin1Char('='), 1).trimmed();
  if (value.size() >= 2 && value.startsWith(QLatin1Char('"')) &&
      value.endsWith(QLatin1Char('"'))) {
    value = value.mid(1, value.size() - 2);
  }
  return value;
}

QString quoted(const QString& value) {
  // Ghostty trims unquoted values, so spaces at the ends need quotes.
  if (value != value.trimmed()) {
    return QLatin1Char('"') + value + QLatin1Char('"');
  }
  return value;
}

}  // namespace

QString ManagedSettings::defaultPath() {
  const QByteArray override = qgetenv("QHOSTTY_SETTINGS_FILE");
  if (!override.isEmpty()) {
    return QString::fromLocal8Bit(override);
  }
  return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
         QStringLiteral("/obake/settings.conf");
}

ManagedSettings::ManagedSettings(QString path) : m_path(std::move(path)) {}

void ManagedSettings::load() {
  m_lines.clear();
  QFile file(m_path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return;
  }
  m_lines = QString::fromUtf8(file.readAll()).split(QLatin1Char('\n'));
  // A trailing newline leaves an empty last element.
  if (!m_lines.isEmpty() && m_lines.last().isEmpty()) {
    m_lines.removeLast();
  }
}

bool ManagedSettings::contains(const QString& key) const {
  for (const QString& line : m_lines) {
    if (keyOf(line) == key) {
      return true;
    }
  }
  return false;
}

QString ManagedSettings::value(const QString& key) const {
  for (qsizetype index = m_lines.size() - 1; index >= 0; --index) {
    if (keyOf(m_lines[index]) == key) {
      return valueOf(m_lines[index]);
    }
  }
  return {};
}

void ManagedSettings::set(const QString& key, const QString& value) {
  const QString line = key + QStringLiteral(" = ") + quoted(value);
  qsizetype first = -1;
  for (qsizetype index = 0; index < m_lines.size(); ++index) {
    if (keyOf(m_lines[index]) != key) {
      continue;
    }
    if (first < 0) {
      first = index;
      m_lines[index] = line;
    } else {
      // A repeated key is collapsed to one line.
      m_lines.removeAt(index--);
    }
  }
  if (first < 0) {
    m_lines.append(line);
  }
}

void ManagedSettings::remove(const QString& key) {
  for (qsizetype index = m_lines.size() - 1; index >= 0; --index) {
    if (keyOf(m_lines[index]) == key) {
      m_lines.removeAt(index);
    }
  }
}

bool ManagedSettings::save(QString* error) const {
  const QFileInfo info(m_path);
  if (!QDir().mkpath(info.absolutePath())) {
    if (error != nullptr) {
      *error = QStringLiteral("Cannot create %1").arg(info.absolutePath());
    }
    return false;
  }

  QStringList lines = m_lines;
  if (!info.exists()) {
    lines.prepend(QString());
    lines.prepend(QStringLiteral(
        "# Saved by the Obake settings dialog. These settings override the "
        "same keys in your Ghostty config."));
  }

  QSaveFile file(m_path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    if (error != nullptr) {
      *error = file.errorString();
    }
    return false;
  }
  file.write(lines.join(QLatin1Char('\n')).toUtf8());
  file.write("\n");
  if (!file.commit()) {
    if (error != nullptr) {
      *error = file.errorString();
    }
    return false;
  }
  return true;
}

namespace {
void loadIfPresent(ghostty_config_t config, const QString& path) {
  if (QFileInfo::exists(path)) {
    const QByteArray encoded = QFile::encodeName(path);
    ghostty_config_load_file(config, encoded.constData());
  }
}
}  // namespace

QString localSettingsPath() {
  return QFileInfo(ManagedSettings::defaultPath()).absolutePath() +
         QStringLiteral("/frontend.conf");
}

bool localSettingEnabled(const QString& key, bool defaultValue) {
  ManagedSettings settings(localSettingsPath());
  settings.load();
  return settings.contains(key)
             ? settings.value(key) == QStringLiteral("true")
             : defaultValue;
}

void loadSettingsFile(ghostty_config_t config) {
  loadIfPresent(config, ManagedSettings::defaultPath());
}

QByteArray kdeDefaultsText() {
  // A wheel notch scrolls as many lines as the desktop says, 3 unless the
  // user changed it in System Settings. Ghostty calls this the multiplier for
  // discrete scrolling, and a touchpad is not affected.
  const int wheelLines = std::clamp(QApplication::wheelScrollLines(), 1, 100);
  // The tab strip carries the new-tab button and the main menu, so it stays
  // visible even with one tab. The tray icon is the way back to a closed
  // window, so closing the last one leaves the application running.
  return "window-show-tab-bar = always\n"
         "quit-after-last-window-closed = false\n"
         "mouse-scroll-multiplier = discrete:" +
         QByteArray::number(wheelLines) + "\n";
}

namespace {

void copyTree(const QDir& from, const QDir& to) {
  QDir().mkpath(to.absolutePath());
  const QFileInfoList entries =
      from.entryInfoList(QDir::Files | QDir::Dirs | QDir::NoDotAndDotDot);
  for (const QFileInfo& entry : entries) {
    const QString target = to.filePath(entry.fileName());
    if (entry.isDir()) {
      copyTree(QDir(entry.absoluteFilePath()), QDir(target));
    } else {
      QFile::copy(entry.absoluteFilePath(), target);
    }
  }
}

}  // namespace

void migrateLegacyConfig() {
  // The application was called Qhostty and kept its files in a directory of
  // that name. Copy them once, and leave the old ones where they are.
  if (!qgetenv("QHOSTTY_SETTINGS_FILE").isEmpty()) {
    return;
  }
  const QDir config(QStandardPaths::writableLocation(
      QStandardPaths::GenericConfigLocation));
  const QDir old(config.filePath(QStringLiteral("qhostty")));
  if (old.exists() && !QFileInfo::exists(config.filePath(QStringLiteral("obake")))) {
    copyTree(old, QDir(config.filePath(QStringLiteral("obake"))));
  }
}

void loadKdeDefaults(ghostty_config_t config) {
  // Every configuration load starts here, before the files are read.
  static const bool migrated = (migrateLegacyConfig(), true);
  Q_UNUSED(migrated);
  QTemporaryFile file;
  if (!file.open()) {
    return;
  }
  file.write(kdeDefaultsText());
  file.close();
  loadIfPresent(config, file.fileName());
}

void loadManagedSettings(ghostty_config_t config) {
  loadSettingsFile(config);
  loadIfPresent(config, shortcutsPath());
}

}  // namespace qhosttykde

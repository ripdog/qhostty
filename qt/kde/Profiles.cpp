#include "Profiles.h"

#include "ManagedSettings.h"

#include <QDir>
#include <QFile>
#include <QFileInfo>

namespace qhosttykde {

QString profilesDirectory() {
  return QFileInfo(ManagedSettings::defaultPath()).absolutePath() +
         QStringLiteral("/profiles");
}

QString profilePath(const QString& name) {
  return profilesDirectory() + QLatin1Char('/') + name +
         QStringLiteral(".conf");
}

QStringList profileNames() {
  QStringList names;
  const QFileInfoList files = QDir(profilesDirectory())
                                  .entryInfoList({QStringLiteral("*.conf")},
                                                 QDir::Files, QDir::Name);
  for (const QFileInfo& file : files) {
    names.append(file.completeBaseName());
  }
  names.sort(Qt::CaseInsensitive);
  return names;
}

bool validProfileName(const QString& name) {
  if (name.trimmed().isEmpty() || name != name.trimmed() ||
      name.startsWith(QLatin1Char('.'))) {
    return false;
  }
  for (const QChar character : name) {
    if (character == QLatin1Char('/') || character == QLatin1Char('\\') ||
        character.isNonCharacter() || character.unicode() < 0x20) {
      return false;
    }
  }
  return true;
}

namespace {

bool fail(QString* error, const QString& message) {
  if (error != nullptr) {
    *error = message;
  }
  return false;
}

}  // namespace

bool createProfile(const QString& name, QString* error) {
  if (!validProfileName(name)) {
    return fail(error, QStringLiteral("Invalid profile name"));
  }
  if (QFileInfo::exists(profilePath(name))) {
    return fail(error, QStringLiteral("A profile with that name exists"));
  }
  return ManagedSettings(profilePath(name)).save(error);
}

bool renameProfile(const QString& from, const QString& to, QString* error) {
  if (!validProfileName(to)) {
    return fail(error, QStringLiteral("Invalid profile name"));
  }
  if (QFileInfo::exists(profilePath(to))) {
    return fail(error, QStringLiteral("A profile with that name exists"));
  }
  QFile file(profilePath(from));
  return file.rename(profilePath(to)) || fail(error, file.errorString());
}

bool removeProfile(const QString& name, QString* error) {
  QFile file(profilePath(name));
  return file.remove() || fail(error, file.errorString());
}

void loadProfile(ghostty_config_t config, const QString& name) {
  if (name.isEmpty() || !validProfileName(name) ||
      !QFileInfo::exists(profilePath(name))) {
    return;
  }
  ghostty_config_load_file(config, QFile::encodeName(profilePath(name)).constData());
}

ProfileLaunch profileLaunch(const QString& name) {
  ProfileLaunch launch;
  if (name.isEmpty() || !validProfileName(name)) {
    return launch;
  }
  ManagedSettings settings(profilePath(name));
  settings.load();
  launch.command = settings.value(QStringLiteral("command")).toUtf8();

  // The config's spellings of a directory, as a path a surface can use.
  QString directory = settings.value(QStringLiteral("working-directory"));
  if (directory == QStringLiteral("home") ||
      directory == QStringLiteral("~")) {
    directory = QDir::homePath();
  } else if (directory.startsWith(QStringLiteral("~/"))) {
    directory = QDir::homePath() + directory.mid(1);
  } else if (directory == QStringLiteral("inherit")) {
    directory.clear();
  }
  launch.workingDirectory = directory.toUtf8();
  return launch;
}

}  // namespace qhosttykde

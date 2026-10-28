#include "ContextMenuEntries.h"
#include "KdeHooks.h"
#include "ManagedSettings.h"
#include "Profiles.h"
#include "SettingFields.h"
#include "SettingsDialog.h"
#include "SettingsSchema.h"

#include <QAction>
#include <QApplication>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QPushButton>
#include <QTabBar>
#include <QTemporaryDir>
#include <QToolButton>
#include <QtTest>

#include <cstring>

namespace {

QString slurp(const QString& path) {
  QFile file(path);
  return file.open(QIODevice::ReadOnly) ? QString::fromUtf8(file.readAll())
                                        : QString();
}

void spit(const QString& path, const QString& contents) {
  QFile file(path);
  QVERIFY2(file.open(QIODevice::WriteOnly), "cannot write test file");
  file.write(contents.toUtf8());
}

QStringList titlesOf(const QMenu* menu) {
  QStringList titles;
  for (const QAction* action : menu->actions()) {
    titles.append(action->isSeparator() ? QStringLiteral("-")
                                        : action->text());
  }
  return titles;
}

}  // namespace

class ProfilesTest : public QObject {
  Q_OBJECT

 private slots:
  void init();
  void namesAreFilesInAProfilesDirectory();
  void invalidNamesAreRefused();
  void launchReadsTheCommandAndDirectory();
  void aProfileOverridesTheSettingsBeneathIt();
  void editorWritesOnlyWhatChanged();
  void settingsPageListsTheProfiles();
  void themePickerFillsTheField();
  void newTabButtonOffersProfilesAndManagement();
  void contextMenuSwitchesAndEditsProfiles();

 private:
  QTemporaryDir m_dir;
};

void ProfilesTest::init() {
  QDir(m_dir.path()).removeRecursively();
  QVERIFY(QDir().mkpath(m_dir.path()));
  qputenv("QHOSTTY_SETTINGS_FILE",
          QFile::encodeName(m_dir.filePath(QStringLiteral("settings.conf"))));
}

void ProfilesTest::namesAreFilesInAProfilesDirectory() {
  QCOMPARE(qhosttykde::profilesDirectory(),
           m_dir.filePath(QStringLiteral("profiles")));
  QVERIFY(qhosttykde::profileNames().isEmpty());

  QVERIFY(qhosttykde::createProfile(QStringLiteral("zsh")));
  QVERIFY(qhosttykde::createProfile(QStringLiteral("Build")));
  QVERIFY(QFile::exists(m_dir.filePath(QStringLiteral("profiles/zsh.conf"))));
  QCOMPARE(qhosttykde::profileNames(), QStringList({"Build", "zsh"}));

  QString error;
  QVERIFY(!qhosttykde::createProfile(QStringLiteral("zsh"), &error));
  QVERIFY(!error.isEmpty());

  QVERIFY(qhosttykde::renameProfile(QStringLiteral("zsh"),
                                    QStringLiteral("fish")));
  QCOMPARE(qhosttykde::profileNames(), QStringList({"Build", "fish"}));
  QVERIFY(!qhosttykde::renameProfile(QStringLiteral("fish"),
                                     QStringLiteral("Build"), &error));

  QVERIFY(qhosttykde::removeProfile(QStringLiteral("Build")));
  QCOMPARE(qhosttykde::profileNames(), QStringList({"fish"}));
  QVERIFY(!qhosttykde::removeProfile(QStringLiteral("Build"), &error));
}

void ProfilesTest::invalidNamesAreRefused() {
  for (const QString& name :
       {QString(), QStringLiteral(" "), QStringLiteral(".hidden"),
        QStringLiteral("a/b"), QStringLiteral("..\\x"),
        QStringLiteral(" padded")}) {
    QVERIFY2(!qhosttykde::validProfileName(name), qPrintable(name));
    QVERIFY(!qhosttykde::createProfile(name));
  }
  QVERIFY(qhosttykde::validProfileName(QStringLiteral("Dev shell 2")));
  QVERIFY(qhosttykde::profileNames().isEmpty());
}

void ProfilesTest::launchReadsTheCommandAndDirectory() {
  QVERIFY(qhosttykde::profileLaunch(QStringLiteral("none")).command.isEmpty());

  QVERIFY(qhosttykde::createProfile(QStringLiteral("p")));
  const QString path = qhosttykde::profilePath(QStringLiteral("p"));
  spit(path,
       QStringLiteral("command = /bin/zsh -l\nworking-directory = ~/src\n"));
  qhosttykde::ProfileLaunch launch =
      qhosttykde::profileLaunch(QStringLiteral("p"));
  QCOMPARE(launch.command, QByteArray("/bin/zsh -l"));
  QCOMPARE(launch.workingDirectory,
           (QDir::homePath() + QStringLiteral("/src")).toUtf8());

  spit(path, QStringLiteral("working-directory = home\n"));
  QCOMPARE(qhosttykde::profileLaunch(QStringLiteral("p")).workingDirectory,
           QDir::homePath().toUtf8());
  // "inherit" is the default, which the new tab already does.
  spit(path, QStringLiteral("working-directory = inherit\n"));
  QVERIFY(qhosttykde::profileLaunch(QStringLiteral("p"))
              .workingDirectory.isEmpty());
}

void ProfilesTest::aProfileOverridesTheSettingsBeneathIt() {
  qhosttykde::ManagedSettings settings;
  settings.set(QStringLiteral("font-size"), QStringLiteral("14"));
  settings.set(QStringLiteral("cursor-style"), QStringLiteral("bar"));
  QVERIFY(settings.save());
  QVERIFY(qhosttykde::createProfile(QStringLiteral("big")));
  spit(qhosttykde::profilePath(QStringLiteral("big")),
       QStringLiteral("font-size = 22\n"));

  const auto read = [](const QString& profile, const char* key) {
    ghostty_config_t config = ghostty_config_new();
    qhosttykde::loadManagedSettings(config);
    qhosttykde::loadProfile(config, profile);
    ghostty_config_finalize(config);
    float size = 0;
    const char* cursor = nullptr;
    ghostty_config_get(config, &size, "font-size", std::strlen("font-size"));
    ghostty_config_get(config, static_cast<void*>(&cursor), "cursor-style",
                       std::strlen("cursor-style"));
    const QString result = std::strcmp(key, "font-size") == 0
                               ? QString::number(size)
                               : QString::fromUtf8(cursor);
    ghostty_config_free(config);
    return result;
  };
  QCOMPARE(read(QString(), "font-size"), QStringLiteral("14"));
  QCOMPARE(read(QStringLiteral("big"), "font-size"), QStringLiteral("22"));
  // What the profile leaves alone comes from beneath it.
  QCOMPARE(read(QStringLiteral("big"), "cursor-style"),
           QStringLiteral("bar"));
  // A profile that does not exist changes nothing.
  QCOMPARE(read(QStringLiteral("gone"), "font-size"), QStringLiteral("14"));
}

void ProfilesTest::editorWritesOnlyWhatChanged() {
  QVERIFY(qhosttykde::createProfile(QStringLiteral("p")));
  const QString path = qhosttykde::profilePath(QStringLiteral("p"));
  spit(path, QStringLiteral("# mine\ncommand = /bin/fish\n"));

  ghostty_config_t config = ghostty_config_new();
  ghostty_config_finalize(config);
  QStringList ran;
  qhosttykde::showProfileEditor(
      nullptr, QStringLiteral("p"),
      {[config]() { return config; }, []() {},
       [&ran](const QString& binding) { ran.append(binding); }});

  QDialog* editor = nullptr;
  for (QWidget* widget : QApplication::topLevelWidgets()) {
    if (widget->objectName() == QStringLiteral("qhostty-kde-profile-editor")) {
      editor = qobject_cast<QDialog*>(widget);
    }
  }
  QVERIFY(editor != nullptr);
  auto* command = editor->findChild<QLineEdit*>(
      QStringLiteral("qhostty-kde-profile-command"));
  auto* size = editor->findChild<QDoubleSpinBox*>(
      QStringLiteral("qhostty-kde-profile-font-size"));
  QVERIFY(command != nullptr && size != nullptr);
  // The profile's own value is shown, and what it inherits for the rest.
  QCOMPARE(command->text(), QStringLiteral("/bin/fish"));
  QCOMPARE(size->value(), 12.0);

  size->setValue(18);
  editor->accept();
  const QString written = slurp(path);
  QVERIFY2(written.contains(QStringLiteral("font-size = 18")),
           qPrintable(written));
  // Untouched options are not written, and the hand-written lines stay.
  QVERIFY(!written.contains(QStringLiteral("cursor-style")));
  QVERIFY(!written.contains(QStringLiteral("background-opacity")));
  QVERIFY(written.contains(QStringLiteral("# mine")));
  QVERIFY(written.contains(QStringLiteral("command = /bin/fish")));
  QCOMPARE(ran, QStringList{QStringLiteral("reload_config")});
  ghostty_config_free(config);
}

void ProfilesTest::settingsPageListsTheProfiles() {
  QVERIFY(qhosttykde::createProfile(QStringLiteral("b")));
  QVERIFY(qhosttykde::createProfile(QStringLiteral("a")));
  QWidget parent;
  qhosttykde::showSettingsDialog(
      &parent, {[]() { return ghostty_config_t(nullptr); }, []() {},
                [](const QString&) {}},
      qhosttykde::profilesPage);

  auto* list = QApplication::activeWindow() == nullptr
                   ? nullptr
                   : QApplication::activeWindow()->findChild<QListWidget*>(
                         QStringLiteral("qhostty-kde-profile-list"));
  if (list == nullptr) {
    for (QWidget* widget : QApplication::topLevelWidgets()) {
      if (auto* found = widget->findChild<QListWidget*>(
              QStringLiteral("qhostty-kde-profile-list"))) {
        list = found;
      }
    }
  }
  QVERIFY(list != nullptr);
  QCOMPARE(list->count(), 2);
  QCOMPARE(list->item(0)->text(), QStringLiteral("a"));
  QCOMPARE(list->item(1)->text(), QStringLiteral("b"));
  QVERIFY(list->isVisible());
  auto* rename = list->window()->findChild<QPushButton*>(
      QStringLiteral("qhostty-kde-profile-rename"));
  QVERIFY(rename != nullptr && rename->isEnabled());
  list->window()->close();
}

void ProfilesTest::themePickerFillsTheField() {
  const QString themes = m_dir.filePath(QStringLiteral("res/themes"));
  QVERIFY(QDir().mkpath(themes));
  spit(themes + QStringLiteral("/Zz Night"),
       QStringLiteral("palette = 1=#ff0000\nbackground = #101010\n"));
  spit(themes + QStringLiteral("/Zz Day"),
       QStringLiteral("background = #ffffff\n"));
  qputenv("GHOSTTY_RESOURCES_DIR",
          QFile::encodeName(m_dir.filePath(QStringLiteral("res"))));
  QVERIFY(qhosttykde::themeNames().indexOf(QStringLiteral("Zz Day")) <
          qhosttykde::themeNames().indexOf(QStringLiteral("Zz Night")));
  QVERIFY(qhosttykde::themeNames().contains(QStringLiteral("Zz Night")));

  auto* edit = new QLineEdit;
  QWidget parent;
  QWidget* row = qhosttykde::withThemeButton(edit, &parent);
  auto* choose = row->findChild<QPushButton*>(
      QStringLiteral("qhostty-kde-choose-theme"));
  QVERIFY(choose != nullptr);

  QTimer::singleShot(0, [] {
    QDialog* picker = nullptr;
    for (QWidget* widget : QApplication::topLevelWidgets()) {
      if (widget->objectName() == QStringLiteral("qhostty-kde-theme-picker")) {
        picker = qobject_cast<QDialog*>(widget);
      }
    }
    QVERIFY(picker != nullptr);
    auto* search = picker->findChild<QLineEdit*>(
        QStringLiteral("qhostty-kde-theme-search"));
    auto* list = picker->findChild<QListWidget*>(
        QStringLiteral("qhostty-kde-theme-list"));
    search->setText(QStringLiteral("zz ni"));
    int shown = 0;
    for (int row = 0; row < list->count(); ++row) {
      shown += list->item(row)->isHidden() ? 0 : 1;
    }
    QCOMPARE(shown, 1);
    list->setCurrentItem(list->findItems("Zz Night", Qt::MatchExactly).first());
    picker->accept();
  });
  QSignalSpy edited(edit, &QLineEdit::textEdited);
  choose->click();
  QCOMPARE(edit->text(), QStringLiteral("Zz Night"));
  QCOMPARE(edited.count(), 1);
  qunsetenv("GHOSTTY_RESOURCES_DIR");
}

void ProfilesTest::newTabButtonOffersProfilesAndManagement() {
  QVERIFY(qhosttykde::createProfile(QStringLiteral("zsh")));
  QWidget window;
  auto* tabBar = new QTabBar(&window);
  QStringList opened;
  QWidget* strip = qhosttykde::wrapTabBar(
      tabBar, {[]() { return ghostty_config_t(nullptr); }, []() {},
               [](const QString&) {},
               [&opened](const QString& name) { opened.append(name); }});
  auto* button = strip->findChild<QToolButton*>(
      QStringLiteral("qhostty-kde-new-tab"));
  QVERIFY(button != nullptr && button->menu() != nullptr);
  QCOMPARE(button->popupMode(), QToolButton::MenuButtonPopup);

  emit button->menu()->aboutToShow();
  QCOMPARE(titlesOf(button->menu()),
           QStringList({"zsh", "-", "Manage Profiles…"}));
  button->menu()->actions().first()->trigger();
  QCOMPARE(opened, QStringList{QStringLiteral("zsh")});

  // With no profiles there is only the way to make one.
  QVERIFY(qhosttykde::removeProfile(QStringLiteral("zsh")));
  emit button->menu()->aboutToShow();
  QCOMPARE(titlesOf(button->menu()), QStringList({"Manage Profiles…"}));
}

void ProfilesTest::contextMenuSwitchesAndEditsProfiles() {
  QVERIFY(qhosttykde::createProfile(QStringLiteral("zsh")));
  QMenu menu;
  QAction* paste = menu.addAction(QStringLiteral("Paste"));
  paste->setData(QStringLiteral("paste_from_clipboard"));
  menu.addAction(QStringLiteral("Other"));

  QString current;
  QStringList switched;
  qhosttykde::decorateContextMenu(
      &menu, {[]() { return ghostty_config_t(nullptr); }, [](const QString&) {},
              []() { return QString(); }, []() { return false; },
              [&current]() { return current; },
              [&switched, &current](const QString& profile) {
                switched.append(profile);
                current = profile;
              }});
  emit menu.aboutToShow();

  QMenu* profiles = menu.findChild<QMenu*>(
      QStringLiteral("qhostty-kde-profile-menu"));
  QAction* edit = menu.findChild<QAction*>(
      QStringLiteral("qhostty-kde-edit-profile"));
  QVERIFY(profiles != nullptr && edit != nullptr);
  // Without a profile there is nothing to edit.
  QVERIFY(!edit->isEnabled());

  emit profiles->aboutToShow();
  QCOMPARE(titlesOf(profiles), QStringList({"Default", "-", "zsh"}));
  QVERIFY(profiles->actions().at(0)->isChecked());
  QVERIFY(!profiles->actions().at(2)->isChecked());

  profiles->actions().at(2)->trigger();
  QCOMPARE(switched, QStringList{QStringLiteral("zsh")});
  emit menu.aboutToShow();
  QVERIFY(edit->isEnabled());
  emit profiles->aboutToShow();
  QVERIFY(profiles->actions().at(2)->isChecked());
  QVERIFY(!profiles->actions().at(0)->isChecked());
}

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  ProfilesTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_Profiles.moc"

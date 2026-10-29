#include "KdeHooks.h"
#include "ManagedSettings.h"
#include "SettingsDialog.h"
#include "SettingsSchema.h"
#include "ShortcutSettings.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDoubleSpinBox>
#include <KKeySequenceWidget>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

#include <cstring>

using namespace qhosttykde;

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

// A finalized configuration loaded from a file, or the defaults.
ghostty_config_t configFrom(const QString& path) {
  ghostty_config_t config = ghostty_config_new();
  if (!path.isEmpty()) {
    ghostty_config_load_file(config, QFile::encodeName(path).constData());
  }
  ghostty_config_finalize(config);
  return config;
}

QStringList diagnostics(ghostty_config_t config) {
  QStringList messages;
  const uint32_t count = ghostty_config_diagnostics_count(config);
  for (uint32_t index = 0; index < count; ++index) {
    messages << QString::fromUtf8(
        ghostty_config_get_diagnostic(config, index).message);
  }
  return messages;
}

}  // namespace

class SettingsTest : public QObject {
  Q_OBJECT

 private slots:
  void initTestCase();
  void init();

  void managedFileKeepsHandWrittenLines();
  void managedFileSetsReplacesAndRemoves();
  void missingManagedFileIsEmpty();

  void everyChoiceIsAcceptedByTheCore();
  void everyRangeIsAcceptedByTheCore();
  void dropDownSizesAreAcceptedByTheCore();
  void textExamplesAreAcceptedByTheCore();
  void managedFileOverridesTheUserConfig();

  void kdeDefaultsShowTheTabStrip();
  void wheelNotchScrollsAsManyLinesAsTheDesktopSays();
  void oldConfigDirectoryIsCopiedOnce();
  void keysSpelledForGhosttyReadBackTheSame();
  void globalInsertForTheDropDown();
  void changingAShortcutUnbindsTheOldKey();
  void shortcutPageSavesToItsOwnFile();

  void applyWritesOnlyWhatChanged();
  void trayIconOptionStaysOutOfTheGhosttyFile();
  void restoreDefaultsDropsTheKeys();
  void dialogStartsFromTheManagedFile();
  void dropDownSizeEditorWritesTheSizeKey();

 private:
  QTemporaryDir m_dir;
  QString m_file;
};

void SettingsTest::initTestCase() {
  QVERIFY(m_dir.isValid());
  m_file = m_dir.filePath(QStringLiteral("settings.conf"));
  qputenv("QHOSTTY_SETTINGS_FILE", QFile::encodeName(m_file));
}

void SettingsTest::init() {
  QFile::remove(m_file);
  QFile::remove(shortcutsPath());
  QFile::remove(localSettingsPath());
}

void SettingsTest::managedFileKeepsHandWrittenLines() {
  spit(m_file,
       QStringLiteral("# my notes\nfont-size = 14\nunknown line\n\n"
                      "theme = \"Some Theme\"\n"));
  ManagedSettings settings;
  settings.load();
  QCOMPARE(settings.value(QStringLiteral("font-size")), QStringLiteral("14"));
  QCOMPARE(settings.value(QStringLiteral("theme")),
           QStringLiteral("Some Theme"));

  settings.set(QStringLiteral("font-size"), QStringLiteral("16"));
  QVERIFY(settings.save());
  QCOMPARE(slurp(m_file),
           QStringLiteral("# my notes\nfont-size = 16\nunknown line\n\n"
                          "theme = \"Some Theme\"\n"));
}

void SettingsTest::managedFileSetsReplacesAndRemoves() {
  ManagedSettings settings;
  settings.load();
  settings.set(QStringLiteral("cursor-style"), QStringLiteral("bar"));
  settings.set(QStringLiteral("font-size"), QStringLiteral("12"));
  settings.set(QStringLiteral("font-size"), QStringLiteral("13"));
  QVERIFY(settings.save());

  ManagedSettings reread;
  reread.load();
  QCOMPARE(reread.value(QStringLiteral("cursor-style")),
           QStringLiteral("bar"));
  QCOMPARE(reread.value(QStringLiteral("font-size")), QStringLiteral("13"));
  QCOMPARE(slurp(m_file).count(QStringLiteral("font-size")), 1);
  QVERIFY(slurp(m_file).startsWith(QLatin1Char('#')));

  reread.remove(QStringLiteral("font-size"));
  QVERIFY(!reread.contains(QStringLiteral("font-size")));
  QVERIFY(reread.save());
  QVERIFY(!slurp(m_file).contains(QStringLiteral("font-size")));
  QVERIFY(slurp(m_file).contains(QStringLiteral("cursor-style = bar")));
}

void SettingsTest::missingManagedFileIsEmpty() {
  ManagedSettings settings;
  settings.load();
  QVERIFY(!settings.contains(QStringLiteral("font-size")));
  QCOMPARE(settings.value(QStringLiteral("font-size")), QString());
}

void SettingsTest::everyChoiceIsAcceptedByTheCore() {
  const QString path = m_dir.filePath(QStringLiteral("choice.conf"));
  for (const SettingsPage& page : settingsPages()) {
    for (const Setting& setting : page.settings) {
      for (const Setting::Choice& choice : setting.choices) {
        const QString line = setting.key + QStringLiteral(" = ") +
                             choice.value;
        spit(path, line + QLatin1Char('\n'));
        ghostty_config_t config = configFrom(path);
        QVERIFY2(diagnostics(config).isEmpty(),
                 qPrintable(line + QStringLiteral(": ") +
                            diagnostics(config).join(QStringLiteral("; "))));
        QCOMPARE(readSetting(config, setting).value_or(QString()),
                 choice.value);
        ghostty_config_free(config);
      }
    }
  }
}

void SettingsTest::everyRangeIsAcceptedByTheCore() {
  const QString path = m_dir.filePath(QStringLiteral("range.conf"));
  for (const SettingsPage& page : settingsPages()) {
    for (const Setting& setting : page.settings) {
      if (setting.kind != Setting::Kind::Real) {
        continue;
      }
      for (const double value : {setting.minimum, setting.maximum}) {
        const QString line = setting.key + QStringLiteral(" = ") +
                             QString::number(value, 'g', 6);
        spit(path, line + QLatin1Char('\n'));
        ghostty_config_t config = configFrom(path);
        QVERIFY2(diagnostics(config).isEmpty(), qPrintable(line));
        QCOMPARE(readSetting(config, setting).value_or(QString()),
                 QString::number(value, 'g', 6));
        ghostty_config_free(config);
      }
    }
  }
}

void SettingsTest::dropDownSizesAreAcceptedByTheCore() {
  Setting setting;
  setting.key = QStringLiteral("quick-terminal-size");
  setting.read = Setting::Read::Size;
  const QString path = m_dir.filePath(QStringLiteral("size.conf"));
  for (const QString& size :
       {QStringLiteral("40%"), QStringLiteral("50%,500px"),
        QStringLiteral("400px,80%"), QStringLiteral("25%,100%")}) {
    spit(path, QStringLiteral("quick-terminal-size = %1\n").arg(size));
    ghostty_config_t config = configFrom(path);
    QVERIFY2(diagnostics(config).isEmpty(), qPrintable(size));
    QCOMPARE(readSetting(config, setting).value_or(QString()), size);
    ghostty_config_free(config);
  }
  ghostty_config_t config = configFrom({});
  QCOMPARE(readSetting(config, setting).value_or(QString()), QString());
  ghostty_config_free(config);
}

void SettingsTest::textExamplesAreAcceptedByTheCore() {
  const QString path = m_dir.filePath(QStringLiteral("text.conf"));
  const QList<QPair<QString, QString>> examples = {
      {QStringLiteral("font-family"), QStringLiteral("JetBrains Mono")},
      {QStringLiteral("window-padding-x"), QStringLiteral("4")},
      {QStringLiteral("window-padding-y"), QStringLiteral("4,8")},
      {QStringLiteral("command"), QStringLiteral("/bin/sh")},
      {QStringLiteral("working-directory"), QStringLiteral("home")},
      {QStringLiteral("scrollback-limit-lines"), QStringLiteral("10000")},
      {QStringLiteral("quick-terminal-size"), QStringLiteral("40%")},
      {QStringLiteral("quick-terminal-size"), QStringLiteral("40%,80%")},
  };
  for (const auto& [key, value] : examples) {
    const QString line = key + QStringLiteral(" = ") + value;
    spit(path, line + QLatin1Char('\n'));
    ghostty_config_t config = configFrom(path);
    QVERIFY2(diagnostics(config).isEmpty(),
             qPrintable(line + QStringLiteral(": ") +
                        diagnostics(config).join(QStringLiteral("; "))));
    ghostty_config_free(config);
  }

  // Every text setting in the dialog is covered by an example.
  for (const SettingsPage& page : settingsPages()) {
    for (const Setting& setting : page.settings) {
      if (setting.kind != Setting::Kind::Text &&
          setting.kind != Setting::Kind::Font) {
        continue;
      }
      bool covered = false;
      for (const auto& example : examples) {
        covered = covered || example.first == setting.key;
      }
      if (setting.key != QStringLiteral("theme")) {
        QVERIFY2(covered, qPrintable(setting.key));
      }
    }
  }
}

void SettingsTest::managedFileOverridesTheUserConfig() {
  const QString user = m_dir.filePath(QStringLiteral("user.conf"));
  spit(user, QStringLiteral("font-size = 10\ncursor-style = block\n"));
  spit(m_file, QStringLiteral("font-size = 21\n"));

  ghostty_config_t config = ghostty_config_new();
  ghostty_config_load_file(config, QFile::encodeName(user).constData());
  loadManagedSettings(config);
  ghostty_config_finalize(config);

  Setting size;
  size.key = QStringLiteral("font-size");
  size.read = Setting::Read::Float;
  Setting cursor;
  cursor.key = QStringLiteral("cursor-style");
  cursor.read = Setting::Read::Enum;
  QCOMPARE(readSetting(config, size).value_or(QString()),
           QStringLiteral("21"));
  QCOMPARE(readSetting(config, cursor).value_or(QString()),
           QStringLiteral("block"));
  QCOMPARE(slurp(user),
           QStringLiteral("font-size = 10\ncursor-style = block\n"));
  ghostty_config_free(config);
}

namespace {

// A finalized configuration holding only keybind lines, as the dialog saves.
ghostty_config_t configWith(const QStringList& lines) {
  const QString path = QDir::temp().filePath(QStringLiteral("qhostty-keys.conf"));
  spit(path, lines.join(QLatin1Char('\n')) + QLatin1Char('\n'));
  ghostty_config_t config = configFrom(path);
  QFile::remove(path);
  return config;
}

}  // namespace

void SettingsTest::oldConfigDirectoryIsCopiedOnce() {
  QTemporaryDir home;
  const QByteArray settingsOverride = qgetenv("QHOSTTY_SETTINGS_FILE");
  const QByteArray configHome = qgetenv("XDG_CONFIG_HOME");
  qunsetenv("QHOSTTY_SETTINGS_FILE");
  qputenv("XDG_CONFIG_HOME", home.path().toUtf8());

  QVERIFY(QDir(home.path()).mkpath(QStringLiteral("qhostty/profiles")));
  spit(home.filePath(QStringLiteral("qhostty/settings.conf")),
       QStringLiteral("font-size = 15\n"));
  spit(home.filePath(QStringLiteral("qhostty/profiles/Build.conf")),
       QStringLiteral("command = make\n"));

  migrateLegacyConfig();
  QCOMPARE(slurp(home.filePath(QStringLiteral("obake/settings.conf"))),
           QStringLiteral("font-size = 15\n"));
  QCOMPARE(slurp(home.filePath(QStringLiteral("obake/profiles/Build.conf"))),
           QStringLiteral("command = make\n"));
  // The old files stay.
  QVERIFY(QFile::exists(home.filePath(QStringLiteral("qhostty/settings.conf"))));

  // Once the new directory exists it is left alone.
  spit(home.filePath(QStringLiteral("obake/settings.conf")),
       QStringLiteral("font-size = 9\n"));
  migrateLegacyConfig();
  QCOMPARE(slurp(home.filePath(QStringLiteral("obake/settings.conf"))),
           QStringLiteral("font-size = 9\n"));

  qputenv("QHOSTTY_SETTINGS_FILE", settingsOverride);
  if (configHome.isEmpty()) {
    qunsetenv("XDG_CONFIG_HOME");
  } else {
    qputenv("XDG_CONFIG_HOME", configHome);
  }
}

void SettingsTest::wheelNotchScrollsAsManyLinesAsTheDesktopSays() {
  const int original = QApplication::wheelScrollLines();
  QApplication::setWheelScrollLines(7);
  QVERIFY(kdeDefaultsText().contains("mouse-scroll-multiplier = discrete:7\n"));
  // Touchpads keep Ghostty's own precision multiplier.
  QVERIFY(!kdeDefaultsText().contains("precision"));

  // The core accepts the line.
  ghostty_config_t config = ghostty_config_new();
  loadKdeDefaults(config);
  ghostty_config_finalize(config);
  QVERIFY2(diagnostics(config).isEmpty(),
           qPrintable(diagnostics(config).join(QStringLiteral("; "))));
  ghostty_config_free(config);

  // Silly values are kept sane.
  QApplication::setWheelScrollLines(100000);
  QVERIFY(kdeDefaultsText().contains("discrete:100\n"));
  QApplication::setWheelScrollLines(original);
}

void SettingsTest::kdeDefaultsShowTheTabStrip() {
  Setting setting;
  setting.key = QStringLiteral("window-show-tab-bar");
  setting.read = Setting::Read::Enum;

  ghostty_config_t config = ghostty_config_new();
  loadKdeDefaults(config);
  ghostty_config_finalize(config);
  QCOMPARE(readSetting(config, setting).value_or(QString()),
           QStringLiteral("always"));
  ghostty_config_free(config);

  // Closing the last window leaves the application in the tray.
  config = ghostty_config_new();
  loadKdeDefaults(config);
  ghostty_config_finalize(config);
  bool quits = true;
  QVERIFY(ghostty_config_get(config, &quits, "quit-after-last-window-closed",
                             std::strlen("quit-after-last-window-closed")));
  QVERIFY(!quits);
  ghostty_config_free(config);

  // A later file still decides.
  const QString user = m_dir.filePath(QStringLiteral("user.conf"));
  spit(user, QStringLiteral("window-show-tab-bar = never\n"));
  config = ghostty_config_new();
  loadKdeDefaults(config);
  ghostty_config_load_file(config, QFile::encodeName(user).constData());
  ghostty_config_finalize(config);
  QCOMPARE(readSetting(config, setting).value_or(QString()),
           QStringLiteral("never"));
  ghostty_config_free(config);
}

void SettingsTest::keysSpelledForGhosttyReadBackTheSame() {
  const QList<QKeySequence> sequences = {
      QKeySequence(Qt::Key_Insert),
      QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_T),
      QKeySequence(Qt::Key_F5),
      QKeySequence(Qt::ALT | Qt::Key_Return),
      QKeySequence(Qt::CTRL | Qt::Key_Tab),
      QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_Tab),
      QKeySequence(Qt::META | Qt::Key_Left),
      QKeySequence(Qt::CTRL | Qt::Key_PageUp),
      QKeySequence(Qt::CTRL | Qt::Key_Comma),
      QKeySequence(Qt::CTRL | Qt::Key_Period),
      QKeySequence(Qt::CTRL | Qt::Key_Minus),
      QKeySequence(Qt::CTRL | Qt::Key_Equal),
      QKeySequence(Qt::CTRL | Qt::Key_Semicolon),
      QKeySequence(Qt::CTRL | Qt::Key_Slash),
      QKeySequence(Qt::CTRL | Qt::Key_BracketLeft),
      QKeySequence(Qt::CTRL | Qt::Key_QuoteLeft),
      QKeySequence(Qt::CTRL | Qt::Key_Space),
      QKeySequence(Qt::CTRL | Qt::Key_Delete),
      QKeySequence(Qt::CTRL | Qt::Key_5),
  };
  for (const QKeySequence& sequence : sequences) {
    const QString trigger = triggerString(sequence);
    QVERIFY2(!trigger.isEmpty(), qPrintable(sequence.toString()));
    ghostty_config_t config =
        configWith({QStringLiteral("keybind = %1=new_tab").arg(trigger)});
    QVERIFY2(diagnostics(config).isEmpty(),
             qPrintable(trigger + QStringLiteral(": ") +
                        diagnostics(config).join(QStringLiteral("; "))));
    QCOMPARE(currentShortcut(config, QStringLiteral("new_tab")).sequence,
             sequence);
    ghostty_config_free(config);
  }

  // A key the table does not name is spelled as the character itself.
  QCOMPARE(triggerString(QKeySequence(Qt::CTRL | Qt::Key_Question)),
           QStringLiteral("ctrl+?"));
  QVERIFY(triggerString(QKeySequence()).isEmpty());
}

void SettingsTest::globalInsertForTheDropDown() {
  const QString action = QStringLiteral("toggle_quick_terminal");
  const QList<ShortcutEdit> edits = {
      {action, {}, {QKeySequence(Qt::Key_Insert), true}}};
  const QStringList lines = keybindLines(edits);
  QCOMPARE(lines,
           QStringList{QStringLiteral("keybind = global:insert=%1").arg(action)});

  ghostty_config_t config = configWith(lines);
  QVERIFY(diagnostics(config).isEmpty());
  const Shortcut shortcut = currentShortcut(config, action);
  QCOMPARE(shortcut.sequence, QKeySequence(Qt::Key_Insert));
  QVERIFY(shortcut.global);
  ghostty_config_free(config);
}

void SettingsTest::changingAShortcutUnbindsTheOldKey() {
  ghostty_config_t base = configFrom({});
  const Shortcut before = currentShortcut(base, QStringLiteral("new_tab"));
  QVERIFY(!before.sequence.isEmpty());

  const Shortcut moved{QKeySequence(Qt::ALT | Qt::Key_T), false};
  const QStringList lines =
      keybindLines({{QStringLiteral("new_tab"), before, moved}});
  QCOMPARE(lines.size(), 2);
  QVERIFY(lines.first().endsWith(QStringLiteral("=unbind")));

  // On top of the defaults, as the real load order does.
  const QString path = m_dir.filePath(QStringLiteral("moved.conf"));
  spit(path, lines.join(QLatin1Char('\n')) + QLatin1Char('\n'));
  ghostty_config_t config = ghostty_config_new();
  ghostty_config_load_file(config, QFile::encodeName(path).constData());
  ghostty_config_finalize(config);
  QCOMPARE(currentShortcut(config, QStringLiteral("new_tab")).sequence,
           moved.sequence);
  QVERIFY(diagnostics(config).isEmpty());
  ghostty_config_free(config);
  ghostty_config_free(base);

  // An unchanged row writes nothing, and no rows removes the file.
  QVERIFY(keybindLines({{QStringLiteral("new_tab"), before, before}})
              .isEmpty());
}

namespace {

struct DialogHarness {
  explicit DialogHarness(QStringList* bindings) {
    config = configFrom({});
    TabStripContext context;
    context.config = [this]() { return config; };
    context.newTab = []() {};
    context.runBinding = [bindings](const QString& binding) {
      bindings->append(binding);
    };
    showSettingsDialog(nullptr, context);
    for (QWidget* widget : QApplication::topLevelWidgets()) {
      if (widget->objectName() == QStringLiteral("qhostty-kde-settings")) {
        dialog = qobject_cast<QDialog*>(widget);
      }
    }
  }

  ~DialogHarness() {
    if (dialog != nullptr) {
      dialog->close();
    }
    QCoreApplication::sendPostedEvents(nullptr, QEvent::DeferredDelete);
    ghostty_config_free(config);
  }

  template <typename T>
  T* field(const char* key) const {
    return dialog->template findChild<T*>(QStringLiteral("qhostty-kde-setting-") +
                                 QLatin1String(key));
  }

  QPushButton* button(QDialogButtonBox::StandardButton which) const {
    return dialog->findChild<QDialogButtonBox*>()->button(which);
  }

  ghostty_config_t config = nullptr;
  QDialog* dialog = nullptr;
};

}  // namespace

void SettingsTest::applyWritesOnlyWhatChanged() {
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);

  auto* apply = harness.button(QDialogButtonBox::Apply);
  QVERIFY(!apply->isEnabled());

  auto* size = harness.field<QDoubleSpinBox>("font-size");
  auto* cursor = harness.field<QComboBox>("cursor-style");
  auto* family = harness.field<QLineEdit>("font-family");
  auto* hide = harness.field<QCheckBox>("mouse-hide-while-typing");
  QVERIFY(size != nullptr && cursor != nullptr && family != nullptr &&
          hide != nullptr);

  size->setValue(19);
  cursor->setCurrentIndex(cursor->findData(QStringLiteral("bar")));
  QVERIFY(apply->isEnabled());
  apply->click();

  QCOMPARE(bindings, QStringList{QStringLiteral("reload_config")});
  ManagedSettings written;
  written.load();
  QCOMPARE(written.value(QStringLiteral("font-size")), QStringLiteral("19"));
  QCOMPARE(written.value(QStringLiteral("cursor-style")),
           QStringLiteral("bar"));
  // Untouched options are left to the user's own config.
  QVERIFY(!written.contains(QStringLiteral("font-family")));
  QVERIFY(!written.contains(QStringLiteral("mouse-hide-while-typing")));
  QVERIFY(!apply->isEnabled());

  // Applying again with nothing changed does not reload.
  apply->click();
  QCOMPARE(bindings.size(), 1);

  // Clearing a text field drops its key.
  family->setText(QStringLiteral("Fira Code"));
  emit family->textEdited(family->text());
  apply->click();
  written.load();
  QCOMPARE(written.value(QStringLiteral("font-family")),
           QStringLiteral("Fira Code"));
  family->clear();
  emit family->textEdited(family->text());
  apply->click();
  written.load();
  QVERIFY(!written.contains(QStringLiteral("font-family")));
  QCOMPARE(bindings.size(), 3);
}

void SettingsTest::trayIconOptionStaysOutOfTheGhosttyFile() {
  QVERIFY(localSettingEnabled(QStringLiteral("show-tray-icon"), true));
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);
  auto* tray = harness.field<QCheckBox>("show-tray-icon");
  QVERIFY(tray != nullptr);
  QVERIFY(tray->isChecked());

  tray->setChecked(false);
  harness.button(QDialogButtonBox::Apply)->click();
  QVERIFY(!localSettingEnabled(QStringLiteral("show-tray-icon"), true));
  // Ghostty has no such key, so its file never sees it and nothing reloads.
  ManagedSettings written;
  written.load();
  QVERIFY(!written.contains(QStringLiteral("show-tray-icon")));
  QVERIFY(!QFile::exists(m_file));
  QVERIFY(bindings.isEmpty());
  QVERIFY(QFile::exists(localSettingsPath()));

  // Restore Defaults brings the icon back.
  harness.button(QDialogButtonBox::RestoreDefaults)->click();
  QVERIFY(tray->isChecked());
  harness.button(QDialogButtonBox::Apply)->click();
  ManagedSettings local(localSettingsPath());
  local.load();
  QVERIFY(!local.contains(QStringLiteral("show-tray-icon")));
  QVERIFY(localSettingEnabled(QStringLiteral("show-tray-icon"), true));
  QFile::remove(localSettingsPath());
}

void SettingsTest::restoreDefaultsDropsTheKeys() {
  spit(m_file, QStringLiteral("# kept\nfont-size = 19\ncursor-style = bar\n"));
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);

  auto* size = harness.field<QDoubleSpinBox>("font-size");
  QCOMPARE(size->value(), 19.0);

  harness.button(QDialogButtonBox::RestoreDefaults)->click();
  QCOMPARE(size->value(), 12.0);
  auto* apply = harness.button(QDialogButtonBox::Apply);
  QVERIFY(apply->isEnabled());
  apply->click();

  ManagedSettings written;
  written.load();
  QVERIFY(!written.contains(QStringLiteral("font-size")));
  QVERIFY(!written.contains(QStringLiteral("cursor-style")));
  QVERIFY(slurp(m_file).contains(QStringLiteral("# kept")));
  QCOMPARE(bindings, QStringList{QStringLiteral("reload_config")});
}

void SettingsTest::dialogStartsFromTheManagedFile() {
  spit(m_file, QStringLiteral("font-family = Fira Code\nquick-terminal-"
                              "position = bottom\n"));
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);

  QCOMPARE(harness.field<QLineEdit>("font-family")->text(),
           QStringLiteral("Fira Code"));
  auto* position = harness.field<QComboBox>("quick-terminal-position");
  QCOMPARE(position->currentData().toString(), QStringLiteral("bottom"));
  QVERIFY(!harness.button(QDialogButtonBox::Apply)->isEnabled());
}

void SettingsTest::shortcutPageSavesToItsOwnFile() {
  spit(m_file, QStringLiteral("font-size = 15\n"));
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);

  auto* key = harness.dialog->findChild<KKeySequenceWidget*>(
      QStringLiteral("qhostty-kde-shortcut-toggle_quick_terminal"));
  auto* global = harness.dialog->findChild<QCheckBox*>(
      QStringLiteral("qhostty-kde-global-toggle_quick_terminal"));
  QVERIFY(key != nullptr && global != nullptr);
  QVERIFY(!global->isEnabled());

  // The first key on the drop-down row ticks Global by itself.
  key->setKeySequence(QKeySequence(Qt::Key_Insert));
  QVERIFY(global->isEnabled());
  QVERIFY(global->isChecked());
  auto* apply = harness.button(QDialogButtonBox::Apply);
  QVERIFY(apply->isEnabled());
  apply->click();

  QCOMPARE(bindings, QStringList{QStringLiteral("reload_config")});
  QCOMPARE(slurp(shortcutsPath())
               .contains(QStringLiteral(
                   "keybind = global:insert=toggle_quick_terminal")),
           true);
  // The settings file is not touched by a shortcut change.
  QCOMPARE(slurp(m_file), QStringLiteral("font-size = 15\n"));

  // What was saved is what the window loads.
  ghostty_config_t config = ghostty_config_new();
  loadManagedSettings(config);
  ghostty_config_finalize(config);
  const Shortcut saved =
      currentShortcut(config, QStringLiteral("toggle_quick_terminal"));
  QCOMPARE(saved.sequence, QKeySequence(Qt::Key_Insert));
  QVERIFY(saved.global);
  ghostty_config_free(config);

  // Defaults drops the override again.
  harness.button(QDialogButtonBox::RestoreDefaults)->click();
  QVERIFY(key->keySequence().isEmpty());
  apply->click();
  QVERIFY(!QFile::exists(shortcutsPath()));
}

void SettingsTest::dropDownSizeEditorWritesTheSizeKey() {
  QStringList bindings;
  DialogHarness harness(&bindings);
  QVERIFY(harness.dialog != nullptr);
  const QString base = QStringLiteral("qhostty-kde-setting-quick-terminal-size");
  const auto find = [&harness](const QString& name) {
    return harness.dialog->findChild<QWidget*>(name);
  };
  auto* primaryUnit = qobject_cast<QComboBox*>(find(base + "-primary-unit"));
  auto* secondaryUnit =
      qobject_cast<QComboBox*>(find(base + "-secondary-unit"));
  auto* secondaryAmount =
      qobject_cast<QDoubleSpinBox*>(find(base + "-secondary-amount"));
  QVERIFY(primaryUnit && secondaryUnit && secondaryAmount);
  QCOMPARE(primaryUnit->currentData().toString(), QString());

  // Only the width set: the height it needs in front of it is the default.
  secondaryUnit->setCurrentIndex(secondaryUnit->findData(QStringLiteral("%")));
  secondaryAmount->setValue(60);
  harness.button(QDialogButtonBox::Apply)->click();
  ManagedSettings written;
  written.load();
  QCOMPARE(written.value(QStringLiteral("quick-terminal-size")),
           QStringLiteral("400px,60%"));

  ghostty_config_t config = configFrom(m_file);
  QVERIFY(diagnostics(config).isEmpty());
  ghostty_config_free(config);
}

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  SettingsTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_Settings.moc"

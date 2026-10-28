#include "KdeHooks.h"
#include "ManagedSettings.h"
#include "SettingsDialog.h"
#include "SettingsSchema.h"

#include <QApplication>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFile>
#include <QLineEdit>
#include <QPushButton>
#include <QTemporaryDir>
#include <QtTest>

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
  void textExamplesAreAcceptedByTheCore();
  void managedFileOverridesTheUserConfig();

  void applyWritesOnlyWhatChanged();
  void restoreDefaultsDropsTheKeys();
  void dialogStartsFromTheManagedFile();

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
      if (setting.kind != Setting::Kind::Text) {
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

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  SettingsTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_Settings.moc"

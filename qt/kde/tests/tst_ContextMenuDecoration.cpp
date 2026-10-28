#include "KdeHooks.h"
#include "KeySequenceFromTrigger.h"

#include <QAction>
#include <QApplication>
#include <QMenu>
#include <QTemporaryFile>
#include <QtTest>

namespace {

ghostty_input_trigger_s unicodeTrigger(uint32_t codepoint, int mods) {
  ghostty_input_trigger_s trigger = {};
  trigger.tag = GHOSTTY_TRIGGER_UNICODE;
  trigger.key.unicode = codepoint;
  trigger.mods = static_cast<ghostty_input_mods_e>(mods);
  return trigger;
}

ghostty_input_trigger_s physicalTrigger(ghostty_input_key_e key, int mods) {
  ghostty_input_trigger_s trigger = {};
  trigger.tag = GHOSTTY_TRIGGER_PHYSICAL;
  trigger.key.physical = key;
  trigger.mods = static_cast<ghostty_input_mods_e>(mods);
  return trigger;
}

}  // namespace

class ContextMenuDecorationTest : public QObject {
  Q_OBJECT

 private slots:
  void unicodeTriggerBecomesUppercaseKey();
  void physicalTriggerMapsToQtKey();
  void unboundActionGivesEmptySequence();
  void menuShowsConfiguredShortcut();
};

void ContextMenuDecorationTest::unicodeTriggerBecomesUppercaseKey() {
  QCOMPARE(keySequenceFromTrigger(unicodeTrigger(
               'c', GHOSTTY_MODS_CTRL | GHOSTTY_MODS_SHIFT)),
           QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_C));
  QCOMPARE(keySequenceFromTrigger(unicodeTrigger(',', GHOSTTY_MODS_SUPER)),
           QKeySequence(Qt::META | Qt::Key_Comma));
}

void ContextMenuDecorationTest::physicalTriggerMapsToQtKey() {
  QCOMPARE(keySequenceFromTrigger(
               physicalTrigger(GHOSTTY_KEY_PAGE_UP, GHOSTTY_MODS_SHIFT)),
           QKeySequence(Qt::SHIFT | Qt::Key_PageUp));
  QCOMPARE(keySequenceFromTrigger(physicalTrigger(GHOSTTY_KEY_F11, 0)),
           QKeySequence(Qt::Key_F11));
  QCOMPARE(keySequenceFromTrigger(
               physicalTrigger(GHOSTTY_KEY_DIGIT_3, GHOSTTY_MODS_ALT)),
           QKeySequence(Qt::ALT | Qt::Key_3));
}

void ContextMenuDecorationTest::unboundActionGivesEmptySequence() {
  QVERIFY(keySequenceFromTrigger(
              physicalTrigger(GHOSTTY_KEY_UNIDENTIFIED, 0))
              .isEmpty());
  ghostty_input_trigger_s catchAll = {};
  catchAll.tag = GHOSTTY_TRIGGER_CATCH_ALL;
  QVERIFY(keySequenceFromTrigger(catchAll).isEmpty());
}

void ContextMenuDecorationTest::menuShowsConfiguredShortcut() {
  QTemporaryFile file;
  QVERIFY(file.open());
  file.write("keybind = clear\nkeybind = ctrl+alt+x=copy_to_clipboard\n");
  file.flush();

  ghostty_config_t config = ghostty_config_new();
  const QByteArray path = file.fileName().toUtf8();
  ghostty_config_load_file(config, path.constData());
  ghostty_config_finalize(config);

  QMenu menu;
  QAction* copy = menu.addAction(QStringLiteral("Copy"));
  copy->setData(QStringLiteral("copy_to_clipboard"));
  QAction* paste = menu.addAction(QStringLiteral("Paste"));
  paste->setData(QStringLiteral("paste_from_clipboard"));
  QMenu* split = menu.addMenu(QStringLiteral("Split"));
  split->setObjectName(QStringLiteral("qhostty-context-split-menu"));
  QAction* splitRight = split->addAction(QStringLiteral("Split Right"));
  splitRight->setData(QStringLiteral("new_split:right"));

  qhosttykde::decorateContextMenu(&menu, [config]() { return config; });
  QVERIFY(!copy->icon().isNull() || QIcon::themeName().isEmpty());
  QVERIFY(!menu.menuAction()->isSeparator());

  emit menu.aboutToShow();
  const QString expected =
      QKeySequence(Qt::CTRL | Qt::ALT | Qt::Key_X)
          .toString(QKeySequence::NativeText);
  QCOMPARE(copy->text(), QStringLiteral("Copy\t") + expected);
  // Only the shortcut hint changes, never the entry's binding.
  QCOMPARE(copy->data().toString(), QStringLiteral("copy_to_clipboard"));
  // The default keybind for paste was cleared with `keybind = clear`.
  QCOMPARE(paste->text(), QStringLiteral("Paste"));

  ghostty_config_free(config);
}

int main(int argc, char** argv) {
  if (ghostty_init(static_cast<uintptr_t>(argc), argv) != 0) {
    return EXIT_FAILURE;
  }
  QApplication app(argc, argv);
  ContextMenuDecorationTest test;
  return QTest::qExec(&test, argc, argv);
}

#include "tst_ContextMenuDecoration.moc"

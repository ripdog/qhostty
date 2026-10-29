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
  void allowMouseTrackingFollowsTheTerminal();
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

  QStringList ran;
  QString workingDirectory = QStringLiteral("/tmp");
  bool readOnly = false;
  qhosttykde::decorateContextMenu(
      &menu, {[config]() { return config; },
              [&ran](const QString& binding) { ran.append(binding); },
              [&workingDirectory]() { return workingDirectory; },
              [&readOnly]() { return readOnly; }});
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

  // Entries added after Paste, in Konsole's order, with no data() binding so
  // the frontend's own list of bindings is unchanged.
  const QList<QAction*> actions = menu.actions();
  const qsizetype pasteIndex = actions.indexOf(paste);
  QStringList titles;
  for (qsizetype index = pasteIndex + 1; index < actions.size(); ++index) {
    QVERIFY(!actions[index]->data().isValid());
    titles.append(actions[index]->text().section(QLatin1Char('\t'), 0, 0));
  }
  QVERIFY(titles.contains(QStringLiteral("Open File Manager")));
  QVERIFY(titles.contains(QStringLiteral("Open Folder With")));
  QVERIFY(titles.contains(QStringLiteral("Find…")));
  QVERIFY(titles.contains(QStringLiteral("Scrollback")));
  QVERIFY(titles.contains(QStringLiteral("Read-Only")));
  QVERIFY(titles.indexOf(QStringLiteral("Open File Manager")) <
          titles.indexOf(QStringLiteral("Find…")));

  auto* readOnlyAction =
      menu.findChild<QAction*>(QStringLiteral("qhostty-kde-read-only"));
  QVERIFY(readOnlyAction != nullptr);
  QVERIFY(readOnlyAction->isCheckable());
  QVERIFY(!readOnlyAction->isChecked());
  readOnlyAction->trigger();
  QCOMPARE(ran, QStringList{QStringLiteral("toggle_readonly")});
  // The check mark follows the terminal, not the click.
  readOnly = true;
  emit menu.aboutToShow();
  QVERIFY(readOnlyAction->isChecked());

  // The folder entries need a working directory.
  QAction* fileManager = nullptr;
  for (QAction* action : menu.actions()) {
    if (action->text() == QStringLiteral("Open File Manager")) {
      fileManager = action;
    }
  }
  QVERIFY(fileManager != nullptr);
  QVERIFY(fileManager->isEnabled());
  workingDirectory.clear();
  emit menu.aboutToShow();
  QVERIFY(!fileManager->isEnabled());

  auto* scrollback =
      menu.findChild<QMenu*>(QStringLiteral("qhostty-kde-scrollback-menu"));
  QVERIFY(scrollback != nullptr);
  ran.clear();
  scrollback->actions().at(3)->trigger();
  QCOMPARE(ran, QStringList{QStringLiteral("jump_to_prompt:-1")});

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

void ContextMenuDecorationTest::allowMouseTrackingFollowsTheTerminal() {
  ghostty_config_t config = ghostty_config_new();
  ghostty_config_finalize(config);
  const auto build = [config](QMenu& menu, QStringList& ran, bool& tracking,
                              bool offerIt) {
    QAction* paste = menu.addAction(QStringLiteral("Paste"));
    paste->setData(QStringLiteral("paste_from_clipboard"));
    menu.addAction(QStringLiteral("Other"));
    qhosttykde::ContextMenuContext context{
        [config]() { return config; },
        [&ran](const QString& binding) { ran.append(binding); },
        []() { return QString(); }, []() { return false; }};
    if (offerIt) {
      context.mouseTracking = [&tracking]() { return tracking; };
    }
    qhosttykde::decorateContextMenu(&menu, context);
  };

  QMenu menu;
  QStringList ran;
  bool tracking = true;
  build(menu, ran, tracking, true);
  auto* action = menu.findChild<QAction*>(
      QStringLiteral("qhostty-kde-mouse-tracking"));
  QVERIFY(action != nullptr);
  QVERIFY(action->isCheckable());
  QCOMPARE(action->text().section(QLatin1Char('\t'), 0, 0),
           QStringLiteral("Allow Mouse Tracking"));
  emit menu.aboutToShow();
  QVERIFY(action->isChecked());
  action->trigger();
  QCOMPARE(ran, QStringList{QStringLiteral("toggle_mouse_reporting")});
  // The core reports the new state; the check mark follows it, not the click.
  tracking = false;
  emit menu.aboutToShow();
  QVERIFY(!action->isChecked());

  // A frontend that cannot say what the state is does not get the entry.
  QMenu without;
  QStringList none;
  build(without, none, tracking, false);
  QVERIFY(without.findChild<QAction*>(
              QStringLiteral("qhostty-kde-mouse-tracking")) == nullptr);
  ghostty_config_free(config);
}

#include "tst_ContextMenuDecoration.moc"

#include "ShortcutHints.h"

#include "KeySequenceFromTrigger.h"

#include <QAction>
#include <QMenu>

namespace qhosttykde {

namespace {

constexpr const char* baseTextProperty = "qhostty-base-text";

}  // namespace

QString bindingOf(const QAction* action) {
  const QString binding = action->data().toString();
  return binding.isEmpty() ? action->property(bindingProperty).toString()
                           : binding;
}

void prepareShortcutHints(QMenu* menu) {
  for (QAction* action : menu->actions()) {
    if (!bindingOf(action).isEmpty()) {
      action->setProperty(baseTextProperty, action->text());
    }
    if (action->menu() != nullptr) {
      prepareShortcutHints(action->menu());
    }
  }
}

void showShortcutHints(QMenu* menu, ghostty_config_t config) {
  for (QAction* action : menu->actions()) {
    const QVariant base = action->property(baseTextProperty);
    if (base.isValid()) {
      const QByteArray binding = bindingOf(action).toUtf8();
      const QKeySequence sequence = keySequenceFromTrigger(
          ghostty_config_trigger(config, binding.constData(),
                                 static_cast<uintptr_t>(binding.size())));
      action->setText(sequence.isEmpty()
                          ? base.toString()
                          : base.toString() + QLatin1Char('\t') +
                                sequence.toString(QKeySequence::NativeText));
    }
    if (action->menu() != nullptr) {
      showShortcutHints(action->menu(), config);
    }
  }
}

}  // namespace qhosttykde

#include "KeySequenceFromTrigger.h"

#include <QChar>

namespace {

Qt::Key qtKeyForPhysical(ghostty_input_key_e key) {
  if (key >= GHOSTTY_KEY_A && key <= GHOSTTY_KEY_Z) {
    return static_cast<Qt::Key>(Qt::Key_A + (key - GHOSTTY_KEY_A));
  }
  if (key >= GHOSTTY_KEY_DIGIT_0 && key <= GHOSTTY_KEY_DIGIT_9) {
    return static_cast<Qt::Key>(Qt::Key_0 + (key - GHOSTTY_KEY_DIGIT_0));
  }
  if (key >= GHOSTTY_KEY_F1 && key <= GHOSTTY_KEY_F25) {
    return static_cast<Qt::Key>(Qt::Key_F1 + (key - GHOSTTY_KEY_F1));
  }

  switch (key) {
    case GHOSTTY_KEY_BACKQUOTE: return Qt::Key_QuoteLeft;
    case GHOSTTY_KEY_BACKSLASH: return Qt::Key_Backslash;
    case GHOSTTY_KEY_BRACKET_LEFT: return Qt::Key_BracketLeft;
    case GHOSTTY_KEY_BRACKET_RIGHT: return Qt::Key_BracketRight;
    case GHOSTTY_KEY_COMMA: return Qt::Key_Comma;
    case GHOSTTY_KEY_EQUAL: return Qt::Key_Equal;
    case GHOSTTY_KEY_MINUS: return Qt::Key_Minus;
    case GHOSTTY_KEY_PERIOD: return Qt::Key_Period;
    case GHOSTTY_KEY_QUOTE: return Qt::Key_Apostrophe;
    case GHOSTTY_KEY_SEMICOLON: return Qt::Key_Semicolon;
    case GHOSTTY_KEY_SLASH: return Qt::Key_Slash;
    case GHOSTTY_KEY_BACKSPACE: return Qt::Key_Backspace;
    case GHOSTTY_KEY_ENTER: return Qt::Key_Return;
    case GHOSTTY_KEY_SPACE: return Qt::Key_Space;
    case GHOSTTY_KEY_TAB: return Qt::Key_Tab;
    case GHOSTTY_KEY_ESCAPE: return Qt::Key_Escape;
    case GHOSTTY_KEY_DELETE: return Qt::Key_Delete;
    case GHOSTTY_KEY_END: return Qt::Key_End;
    case GHOSTTY_KEY_HOME: return Qt::Key_Home;
    case GHOSTTY_KEY_INSERT: return Qt::Key_Insert;
    case GHOSTTY_KEY_PAGE_DOWN: return Qt::Key_PageDown;
    case GHOSTTY_KEY_PAGE_UP: return Qt::Key_PageUp;
    case GHOSTTY_KEY_ARROW_DOWN: return Qt::Key_Down;
    case GHOSTTY_KEY_ARROW_LEFT: return Qt::Key_Left;
    case GHOSTTY_KEY_ARROW_RIGHT: return Qt::Key_Right;
    case GHOSTTY_KEY_ARROW_UP: return Qt::Key_Up;
    default: return Qt::Key_unknown;
  }
}

Qt::Key qtKeyForUnicode(uint32_t codepoint) {
  // Qt names printable keys by their uppercase Unicode value.
  if (codepoint == 0 || !QChar::isPrint(codepoint)) {
    return Qt::Key_unknown;
  }
  return static_cast<Qt::Key>(QChar::toUpper(codepoint));
}

}  // namespace

QKeySequence keySequenceFromTrigger(const ghostty_input_trigger_s& trigger) {
  Qt::Key key = Qt::Key_unknown;
  switch (trigger.tag) {
    case GHOSTTY_TRIGGER_PHYSICAL:
      key = qtKeyForPhysical(trigger.key.physical);
      break;
    case GHOSTTY_TRIGGER_UNICODE:
      key = qtKeyForUnicode(trigger.key.unicode);
      break;
    case GHOSTTY_TRIGGER_CATCH_ALL:
      break;
  }
  if (key == Qt::Key_unknown) {
    return {};
  }

  Qt::KeyboardModifiers mods;
  if ((trigger.mods & GHOSTTY_MODS_SHIFT) != 0) mods |= Qt::ShiftModifier;
  if ((trigger.mods & GHOSTTY_MODS_CTRL) != 0) mods |= Qt::ControlModifier;
  if ((trigger.mods & GHOSTTY_MODS_ALT) != 0) mods |= Qt::AltModifier;
  if ((trigger.mods & GHOSTTY_MODS_SUPER) != 0) mods |= Qt::MetaModifier;
  return QKeySequence(QKeyCombination(mods, key));
}

#include "ShortcutSettings.h"

#include "KdeHooks.h"
#include "KeySequenceFromTrigger.h"
#include "ManagedSettings.h"

#include <KLocalizedString>

#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>

#include <cstring>

namespace qhosttykde {

namespace {

QString keyName(Qt::Key key) {
  if (key >= Qt::Key_A && key <= Qt::Key_Z) {
    return QString(QChar(u'a' + (key - Qt::Key_A)));
  }
  if (key >= Qt::Key_0 && key <= Qt::Key_9) {
    return QString(QChar(u'0' + (key - Qt::Key_0)));
  }
  if (key >= Qt::Key_F1 && key <= Qt::Key_F25) {
    return QStringLiteral("f%1").arg(key - Qt::Key_F1 + 1);
  }

  switch (key) {
    case Qt::Key_Insert: return QStringLiteral("insert");
    case Qt::Key_Delete: return QStringLiteral("delete");
    case Qt::Key_Home: return QStringLiteral("home");
    case Qt::Key_End: return QStringLiteral("end");
    case Qt::Key_PageUp: return QStringLiteral("page_up");
    case Qt::Key_PageDown: return QStringLiteral("page_down");
    case Qt::Key_Up: return QStringLiteral("arrow_up");
    case Qt::Key_Down: return QStringLiteral("arrow_down");
    case Qt::Key_Left: return QStringLiteral("arrow_left");
    case Qt::Key_Right: return QStringLiteral("arrow_right");
    case Qt::Key_Tab:
    case Qt::Key_Backtab: return QStringLiteral("tab");
    case Qt::Key_Return:
    case Qt::Key_Enter: return QStringLiteral("enter");
    case Qt::Key_Escape: return QStringLiteral("escape");
    case Qt::Key_Backspace: return QStringLiteral("backspace");
    case Qt::Key_Space: return QStringLiteral("space");
    case Qt::Key_Comma: return QStringLiteral("comma");
    case Qt::Key_Period: return QStringLiteral("period");
    case Qt::Key_Minus: return QStringLiteral("minus");
    case Qt::Key_Equal: return QStringLiteral("equal");
    case Qt::Key_Semicolon: return QStringLiteral("semicolon");
    case Qt::Key_Apostrophe: return QStringLiteral("quote");
    case Qt::Key_Slash: return QStringLiteral("slash");
    case Qt::Key_Backslash: return QStringLiteral("backslash");
    case Qt::Key_BracketLeft: return QStringLiteral("bracket_left");
    case Qt::Key_BracketRight: return QStringLiteral("bracket_right");
    case Qt::Key_QuoteLeft: return QStringLiteral("backquote");
    case Qt::Key_Print: return QStringLiteral("print_screen");
    case Qt::Key_Pause: return QStringLiteral("pause");
    case Qt::Key_ScrollLock: return QStringLiteral("scroll_lock");
    default: break;
  }

  // Other printable keys are written as the character itself, which Ghostty
  // reads as a Unicode trigger. + and = would end the trigger early.
  const auto character = static_cast<char32_t>(key);
  if (key < 0x110000 && QChar::isPrint(character) && key != Qt::Key_Plus) {
    return QString::fromUcs4(&character, 1).toLower();
  }
  return {};
}

QString bindingSpelling(const Shortcut& shortcut, const QString& action) {
  return QStringLiteral("keybind = %1%2=%3")
      .arg(shortcut.global ? QStringLiteral("global:") : QString(),
           triggerString(shortcut.sequence), action);
}

}  // namespace

QList<ShortcutAction> shortcutActions() {
  return {
      {QStringLiteral("new_tab"), i18n("New Tab"), QStringLiteral("tab-new")},
      {QStringLiteral("close_tab"), i18n("Close Tab"),
       QStringLiteral("tab-close")},
      {QStringLiteral("close_surface"), i18n("Close Terminal"),
       QStringLiteral("window-close")},
      {QStringLiteral("new_window"), i18n("New Window"),
       QStringLiteral("window-new")},
      {QStringLiteral("next_tab"), i18n("Next Tab"),
       QStringLiteral("go-next")},
      {QStringLiteral("previous_tab"), i18n("Previous Tab"),
       QStringLiteral("go-previous")},
      {QStringLiteral("new_split:right"), i18n("Split Left/Right"),
       QStringLiteral("view-split-left-right")},
      {QStringLiteral("new_split:down"), i18n("Split Top/Bottom"),
       QStringLiteral("view-split-top-bottom")},
      {QStringLiteral("copy_to_clipboard"), i18n("Copy"),
       QStringLiteral("edit-copy")},
      {QStringLiteral("paste_from_clipboard"), i18n("Paste"),
       QStringLiteral("edit-paste")},
      {QStringLiteral("start_search"), i18n("Find…"),
       QStringLiteral("edit-find")},
      {QStringLiteral("increase_font_size:1"), i18n("Larger Font"),
       QStringLiteral("zoom-in")},
      {QStringLiteral("decrease_font_size:1"), i18n("Smaller Font"),
       QStringLiteral("zoom-out")},
      {QStringLiteral("reset_font_size"), i18n("Default Font Size"),
       QStringLiteral("zoom-original")},
      {QStringLiteral("toggle_fullscreen"), i18n("Full Screen"),
       QStringLiteral("view-fullscreen")},
      {QStringLiteral("toggle_command_palette"), i18n("Command Palette"),
       QStringLiteral("system-search")},
      {QStringLiteral("toggle_quick_terminal"),
       i18n("Show or Hide the Drop-down Terminal"),
       QStringLiteral("window-duplicate")},
      {QStringLiteral("reload_config"), i18n("Reload Configuration"),
       QStringLiteral("view-refresh")},
      {QStringLiteral("quit"), i18n("Quit"),
       QStringLiteral("application-exit")},
  };
}

QString shortcutsPath() {
  return QFileInfo(ManagedSettings::defaultPath()).absolutePath() +
         QStringLiteral("/shortcuts.conf");
}

QString triggerString(const QKeySequence& sequence) {
  if (sequence.isEmpty()) {
    return {};
  }
  const QKeyCombination combination = sequence[0];
  QString name = keyName(combination.key());
  if (name.isEmpty()) {
    return {};
  }

  QStringList parts;
  const Qt::KeyboardModifiers mods = combination.keyboardModifiers();
  if (mods.testFlag(Qt::ControlModifier)) parts << QStringLiteral("ctrl");
  if (mods.testFlag(Qt::ShiftModifier) ||
      combination.key() == Qt::Key_Backtab) {
    parts << QStringLiteral("shift");
  }
  if (mods.testFlag(Qt::AltModifier)) parts << QStringLiteral("alt");
  if (mods.testFlag(Qt::MetaModifier)) parts << QStringLiteral("super");
  parts << name;
  return parts.join(QLatin1Char('+'));
}

Shortcut currentShortcut(ghostty_config_t config, const QString& action) {
  struct Search {
    QKeySequence sequence;
    QString action;
    bool global = false;
  } search;
  if (config == nullptr) {
    return {};
  }

  const QByteArray encoded = action.toUtf8();
  search.sequence = keySequenceFromTrigger(
      ghostty_config_trigger(config, encoded.constData(),
                             static_cast<uintptr_t>(encoded.size())));
  search.action = action;
  if (search.sequence.isEmpty()) {
    return {};
  }

  ghostty_config_enumerate_global_keybinds(
      config, &search,
      [](void* userdata, ghostty_input_trigger_s trigger, const char* name,
         uintptr_t length) {
        auto* search = static_cast<Search*>(userdata);
        if (QString::fromUtf8(name, static_cast<qsizetype>(length)) ==
                search->action &&
            keySequenceFromTrigger(trigger) == search->sequence) {
          search->global = true;
        }
        return true;
      });
  return {search.sequence, search.global};
}

ghostty_config_t baseConfig() {
  ghostty_config_t config = ghostty_config_new();
  if (config == nullptr) {
    return nullptr;
  }
  loadKdeDefaults(config);
  ghostty_config_load_default_files(config);
  loadSettingsFile(config);
  ghostty_config_finalize(config);
  return config;
}

QStringList keybindLines(const QList<ShortcutEdit>& edits) {
  QStringList lines;
  for (const ShortcutEdit& edit : edits) {
    if (edit.now == edit.base) {
      continue;
    }
    const QString baseTrigger = triggerString(edit.base.sequence);
    if (!baseTrigger.isEmpty() && edit.base.sequence != edit.now.sequence) {
      lines << QStringLiteral("keybind = %1=unbind").arg(baseTrigger);
    }
    if (!edit.now.sequence.isEmpty() &&
        !triggerString(edit.now.sequence).isEmpty()) {
      lines << bindingSpelling(edit.now, edit.action);
    }
  }
  return lines;
}

bool saveShortcuts(const QStringList& lines, QString* error) {
  const QString path = shortcutsPath();
  if (lines.isEmpty()) {
    QFile::remove(path);
    return true;
  }
  if (!QDir().mkpath(QFileInfo(path).absolutePath())) {
    if (error != nullptr) {
      *error = QStringLiteral("Cannot create %1")
                   .arg(QFileInfo(path).absolutePath());
    }
    return false;
  }

  QSaveFile file(path);
  if (!file.open(QIODevice::WriteOnly | QIODevice::Text)) {
    if (error != nullptr) {
      *error = file.errorString();
    }
    return false;
  }
  file.write(
      "# Written by the Qhostty settings dialog, which replaces this file "
      "each time it saves.\n");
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

}  // namespace qhosttykde

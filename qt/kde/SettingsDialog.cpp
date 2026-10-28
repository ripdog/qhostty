#include "SettingsDialog.h"

#include "ManagedSettings.h"
#include "SettingsSchema.h"
#include "ShortcutSettings.h"

#include <KFontChooser>
#include <KKeySequenceWidget>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>
#include <KPageDialog>
#include <KPageWidgetModel>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QIcon>
#include <QLineEdit>
#include <QPointer>
#include <QSignalBlocker>
#include <QPushButton>
#include <QScrollArea>
#include <QScrollBar>
#include <QVBoxLayout>

#include <functional>

namespace qhosttykde {

namespace {

// The drop-down terminal's size: two dimensions, each a percentage of the
// screen, pixels, or left to Ghostty. Which is the width and which the height
// depends on the edge the terminal comes from.
class SizeEdit : public QWidget {
 public:
  explicit SizeEdit(const QString& name) {
    auto* grid = new QGridLayout(this);
    grid->setContentsMargins(0, 0, 0, 0);
    const char* axes[] = {"primary", "secondary"};
    for (int index = 0; index < 2; ++index) {
      m_label[index] = new QLabel;
      m_unit[index] = new QComboBox;
      m_unit[index]->setObjectName(name + QLatin1Char('-') +
                                   QLatin1String(axes[index]) +
                                   QStringLiteral("-unit"));
      m_unit[index]->addItem(i18n("Fill the screen"), QString());
      m_unit[index]->addItem(i18n("Percent of screen"), QStringLiteral("%"));
      m_unit[index]->addItem(i18n("Pixels"), QStringLiteral("px"));
      m_amount[index] = new QDoubleSpinBox;
      m_amount[index]->setObjectName(name + QLatin1Char('-') +
                                     QLatin1String(axes[index]) +
                                     QStringLiteral("-amount"));
      grid->addWidget(m_label[index], index, 0);
      grid->addWidget(m_unit[index], index, 1);
      grid->addWidget(m_amount[index], index, 2);
      grid->setColumnStretch(1, 1);
      showUnit(index);
      connect(m_unit[index], &QComboBox::currentIndexChanged, this,
              [this, index]() {
                showUnit(index);
                notify();
              });
      connect(m_amount[index], &QDoubleSpinBox::valueChanged, this,
              [this]() { notify(); });
    }
    setPosition(QStringLiteral("top"));
  }

  void onChanged(std::function<void()> callback) {
    m_changed = std::move(callback);
  }

  // Which dimension the first value sets depends on the edge: the height on
  // the top and bottom, the width on the left and right. A centred terminal
  // follows the screen's shape, and the width is first on a landscape one.
  void setPosition(const QString& position) {
    const bool widthFirst = position != QStringLiteral("top") &&
                            position != QStringLiteral("bottom");
    m_centered = position == QStringLiteral("center");
    m_label[0]->setText(widthFirst ? i18n("Width:") : i18n("Height:"));
    m_label[1]->setText(widthFirst ? i18n("Height:") : i18n("Width:"));
    // Edges default to filling the screen; a centred terminal does not.
    for (QComboBox* unit : m_unit) {
      unit->setItemText(0, m_centered ? i18n("Default size")
                                      : i18n("Fill the screen"));
    }
    m_label[0]->setToolTip(m_centered ? i18n("On a portrait screen, the "
                                             "first value is the height.")
                                      : QString());
  }

  [[nodiscard]] QString value() const {
    const QString primary = axis(0);
    const QString secondary = axis(1);
    if (primary.isEmpty() && secondary.isEmpty()) {
      return {};
    }
    // The second value has to follow a first, so a first left to Ghostty
    // is written as the size it already uses.
    return (primary.isEmpty() ? QString::fromLatin1(m_centered ? "800px"
                                                                : "400px")
                              : primary) +
           (secondary.isEmpty() ? QString() : QLatin1Char(',') + secondary);
  }

  void setValue(const QString& value) {
    const QStringList parts = value.split(QLatin1Char(','));
    for (int index = 0; index < 2; ++index) {
      const QSignalBlocker unit(m_unit[index]);
      const QSignalBlocker amount(m_amount[index]);
      const QString part = index < parts.size() ? parts[index].trimmed()
                                                : QString();
      const bool percent = part.endsWith(QLatin1Char('%'));
      const bool pixels = part.endsWith(QStringLiteral("px"));
      m_unit[index]->setCurrentIndex(percent ? 1 : pixels ? 2 : 0);
      showUnit(index);
      if (percent || pixels) {
        m_amount[index]->setValue(
            part.left(part.size() - (percent ? 1 : 2)).toDouble());
      }
    }
  }

 private:
  QString axis(int index) const {
    const QString unit = m_unit[index]->currentData().toString();
    return unit.isEmpty()
               ? QString()
               : QString::number(m_amount[index]->value(), 'g', 6) + unit;
  }

  void showUnit(int index) {
    const QString unit = m_unit[index]->currentData().toString();
    m_amount[index]->setVisible(!unit.isEmpty());
    if (unit == QStringLiteral("%")) {
      m_amount[index]->setRange(1, 100);
      m_amount[index]->setDecimals(0);
      m_amount[index]->setSingleStep(5);
      m_amount[index]->setSuffix(QStringLiteral("%"));
    } else if (unit == QStringLiteral("px")) {
      m_amount[index]->setRange(100, 20000);
      m_amount[index]->setDecimals(0);
      m_amount[index]->setSingleStep(50);
      m_amount[index]->setSuffix(i18n(" px"));
    }
  }

  void notify() {
    if (m_changed) {
      m_changed();
    }
  }

  bool m_centered = false;
  QLabel* m_label[2] = {};
  QComboBox* m_unit[2] = {};
  QDoubleSpinBox* m_amount[2] = {};
  std::function<void()> m_changed;
};

class SettingsDialog : public KPageDialog {
 public:
  SettingsDialog(const TabStripContext& context, QWidget* parent)
      : KPageDialog(parent), m_context(context), m_settings() {
    setObjectName(QStringLiteral("qhostty-kde-settings"));
    setWindowTitle(i18n("Configure Qhostty"));
    setFaceType(List);
    setStandardButtons(QDialogButtonBox::Ok | QDialogButtonBox::Apply |
                       QDialogButtonBox::Cancel |
                       QDialogButtonBox::RestoreDefaults);
    setAttribute(Qt::WA_DeleteOnClose);

    m_settings.load();
    ghostty_config_t config = context.config ? context.config() : nullptr;
    const ghostty_config_t defaults = ghostty_config_new();
    if (defaults != nullptr) {
      loadKdeDefaults(defaults);
      ghostty_config_finalize(defaults);
    }

    for (const SettingsPage& page : settingsPages()) {
      addSettingsPage(page, config, defaults);
    }
    if (defaults != nullptr) {
      ghostty_config_free(defaults);
    }
    // The size's labels say width or height depending on the edge.
    for (const Field& position : m_fields) {
      if (position.setting.key != QStringLiteral("quick-terminal-position")) {
        continue;
      }
      for (const Field& field : m_fields) {
        auto* size = dynamic_cast<SizeEdit*>(field.widget);
        auto* box = qobject_cast<QComboBox*>(position.widget);
        if (size == nullptr || box == nullptr) {
          continue;
        }
        size->setPosition(box->currentData().toString());
        connect(box, &QComboBox::currentIndexChanged, size, [size, box]() {
          size->setPosition(box->currentData().toString());
        });
      }
    }
    addShortcutsPage(config);

    connect(buttonBox(), &QDialogButtonBox::clicked, this,
            [this](QAbstractButton* button) {
              switch (buttonBox()->standardButton(button)) {
                case QDialogButtonBox::Apply:
                  apply();
                  break;
                case QDialogButtonBox::RestoreDefaults:
                  restoreDefaults();
                  break;
                default:
                  break;
              }
            });
    updateButtons();
    resize(sizeHint().expandedTo(QSize(640, 420)));
  }

  void accept() override {
    if (apply()) {
      KPageDialog::accept();
    }
  }

  // Writes what changed to the settings files and reloads. Returns false if
  // something could not be saved.
  bool apply() {
    bool changed = false;
    if (!shortcutsValid()) {
      return false;
    }
    for (Field& field : m_fields) {
      const QString& key = field.setting.key;
      if (field.reset) {
        if (m_settings.contains(key)) {
          m_settings.remove(key);
          changed = true;
        }
      } else {
        const QString value = valueOf(field);
        if (value == field.initial) {
          continue;
        }
        if (value.isEmpty()) {
          m_settings.remove(key);
        } else {
          m_settings.set(key, value);
        }
        changed = true;
      }
    }

    bool shortcutsChanged = false;
    for (const ShortcutRow& row : m_shortcuts) {
      shortcutsChanged = shortcutsChanged || shortcutOf(row) != row.initial;
    }

    if (changed || shortcutsChanged) {
      QString error;
      if (changed && !m_settings.save(&error)) {
        KMessageBox::error(this,
                           i18n("The settings could not be saved to %1: %2",
                                m_settings.path(), error));
        return false;
      }
      if (shortcutsChanged) {
        QList<ShortcutEdit> edits;
        for (const ShortcutRow& row : m_shortcuts) {
          edits.append({row.action.action, row.base, shortcutOf(row)});
        }
        if (!saveShortcuts(keybindLines(edits), &error)) {
          KMessageBox::error(
              this, i18n("The shortcuts could not be saved to %1: %2",
                         shortcutsPath(), error));
          return false;
        }
      }
      if (m_context.runBinding) {
        m_context.runBinding(QStringLiteral("reload_config"));
      }
    }

    for (Field& field : m_fields) {
      field.initial = valueOf(field);
      field.reset = false;
    }
    for (ShortcutRow& row : m_shortcuts) {
      row.initial = shortcutOf(row);
    }
    updateButtons();
    return true;
  }

 private:
  struct Field {
    Setting setting;
    QWidget* widget = nullptr;
    // What the widget showed when it was last applied or loaded.
    QString initial;
    // Set by Restore Defaults: the key is dropped instead of written.
    bool reset = false;
    // The value Ghostty uses when nothing sets the option.
    QString fallback;
  };

  struct ShortcutRow {
    ShortcutAction action;
    KKeySequenceWidget* key = nullptr;
    QCheckBox* global = nullptr;
    // What the configuration gives without the dialog's own shortcuts.
    Shortcut base;
    // What the row showed when it was last applied or loaded.
    Shortcut initial;
  };

  static Shortcut shortcutOf(const ShortcutRow& row) {
    return {row.key->keySequence(), row.global->isChecked()};
  }

  static void setShortcut(const ShortcutRow& row, const Shortcut& shortcut) {
    const QSignalBlocker keyBlocker(row.key);
    const QSignalBlocker globalBlocker(row.global);
    row.key->setKeySequence(shortcut.sequence, KKeySequenceWidget::NoValidate);
    row.global->setChecked(shortcut.global);
    row.global->setEnabled(!shortcut.sequence.isEmpty());
  }

  void addShortcutsPage(ghostty_config_t config) {
    auto* widget = new QWidget(this);
    auto* column = new QVBoxLayout(widget);
    column->setContentsMargins(0, 0, 0, 0);

    auto* notice = new KMessageWidget(
        i18n("A shortcut marked Global also works while another window has "
             "focus. Shortcuts here are kept in their own file, and your "
             "Ghostty config is never changed."),
        widget);
    notice->setMessageType(KMessageWidget::Information);
    notice->setCloseButtonVisible(false);
    notice->setWordWrap(true);
    column->addWidget(notice);

    auto* grid = new QGridLayout;
    grid->setColumnStretch(1, 1);
    grid->addWidget(new QLabel(i18n("Action")), 0, 0);
    grid->addWidget(new QLabel(i18n("Shortcut")), 0, 1);
    auto* globalHeader = new QLabel(i18n("Global"));
    globalHeader->setToolTip(i18n("Works while another window has focus"));
    grid->addWidget(globalHeader, 0, 2);

    // Without the dialog's own file, so a row can tell what it changed.
    ghostty_config_t base = baseConfig();
    int line = 1;
    for (const ShortcutAction& action : shortcutActions()) {
      ShortcutRow row;
      row.action = action;
      row.key = new KKeySequenceWidget;
      row.key->setObjectName(QStringLiteral("qhostty-kde-shortcut-") +
                             action.action);
      row.key->setCheckForConflictsAgainst(KKeySequenceWidget::None);
      row.key->setMultiKeyShortcutsAllowed(false);
      row.key->setPatterns(KKeySequenceRecorder::Key |
                           KKeySequenceRecorder::ModifierAndKey);
      row.key->setClearButtonShown(true);
      row.global = new QCheckBox;
      row.global->setObjectName(QStringLiteral("qhostty-kde-global-") +
                                action.action);
      row.global->setToolTip(
          i18n("Works while another window has focus"));

      auto* label = new QLabel(action.label);
      auto* icon = new QLabel;
      icon->setPixmap(QIcon::fromTheme(action.icon).pixmap(16, 16));
      auto* name = new QHBoxLayout;
      name->addWidget(icon);
      name->addWidget(label, 1);
      grid->addLayout(name, line, 0);
      grid->addWidget(row.key, line, 1);
      grid->addWidget(row.global, line, 2, Qt::AlignCenter);
      ++line;

      row.base = currentShortcut(base, action.action);
      setShortcut(row, currentShortcut(config, action.action));
      row.initial = shortcutOf(row);

      auto changed = [this, key = row.key]() {
        for (const ShortcutRow& other : m_shortcuts) {
          if (other.key == key) {
            // A drop-down terminal that only answers while a Qhostty window
            // has focus is rarely what is wanted, so recording its first key
            // ticks Global. It can be unticked.
            if (!other.global->isEnabled() && !key->keySequence().isEmpty() &&
                other.action.action ==
                    QStringLiteral("toggle_quick_terminal")) {
              other.global->setChecked(true);
            }
            other.global->setEnabled(!key->keySequence().isEmpty());
          }
        }
        updateButtons();
      };
      connect(row.key, &KKeySequenceWidget::keySequenceChanged, this,
              changed);
      connect(row.global, &QCheckBox::toggled, this, changed);
      m_shortcuts.append(row);
    }
    if (base != nullptr) {
      ghostty_config_free(base);
    }

    auto* scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto* inner = new QWidget;
    auto* innerColumn = new QVBoxLayout(inner);
    innerColumn->setContentsMargins(0, 0, 0, 0);
    innerColumn->addLayout(grid);
    innerColumn->addStretch();
    scroll->setWidget(inner);
    // Wide enough for every column, so Global is never hidden behind a
    // scroll bar the user has to find.
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setMinimumWidth(inner->sizeHint().width() +
                            scroll->verticalScrollBar()->sizeHint().width() +
                            2 * scroll->frameWidth());
    column->addWidget(scroll, 1);

    auto* item = new KPageWidgetItem(widget, i18n("Shortcuts"));
    item->setHeader(i18n("Shortcuts"));
    item->setIcon(QIcon::fromTheme(QStringLiteral("preferences-desktop-keyboard")));
    addPage(item);
  }

  // Two actions on one key would leave one of them unreachable. Only rows
  // the user changed are checked: what the configuration already does is not
  // this dialog's to refuse.
  bool shortcutsValid() {
    for (qsizetype first = 0; first < m_shortcuts.size(); ++first) {
      const ShortcutRow& row = m_shortcuts[first];
      const QKeySequence sequence = row.key->keySequence();
      const bool edited = shortcutOf(row) != row.initial;
      if (sequence.isEmpty()) {
        continue;
      }
      if (edited && triggerString(sequence).isEmpty()) {
        KMessageBox::error(
            this, i18n("Ghostty has no name for the key in %1.",
                       sequence.toString(QKeySequence::NativeText)));
        return false;
      }
      for (qsizetype second = first + 1; second < m_shortcuts.size();
           ++second) {
        const ShortcutRow& other = m_shortcuts[second];
        if (other.key->keySequence() == sequence &&
            (edited || shortcutOf(other) != other.initial)) {
          KMessageBox::error(
              this, i18n("%1 is used for both %2 and %3.",
                         sequence.toString(QKeySequence::NativeText),
                         row.action.label, other.action.label));
          return false;
        }
      }
    }
    return true;
  }

  void addSettingsPage(const SettingsPage& page,
                       ghostty_config_t config,
                       ghostty_config_t defaults) {
    auto* widget = new QWidget(this);
    auto* column = new QVBoxLayout(widget);
    column->setContentsMargins(0, 0, 0, 0);

    auto* notice = new KMessageWidget(
        i18n("Settings here override the same options in your Ghostty config "
             "file, which is never changed."),
        widget);
    notice->setMessageType(KMessageWidget::Information);
    notice->setCloseButtonVisible(false);
    notice->setWordWrap(true);
    column->addWidget(notice);

    auto* form = new QFormLayout;
    column->addLayout(form);
    column->addStretch();

    for (const Setting& setting : page.settings) {
      Field field;
      field.setting = setting;
      field.widget = makeWidget(setting);
      field.widget->setObjectName(QStringLiteral("qhostty-kde-setting-") +
                                  setting.key);
      form->addRow(setting.kind == Setting::Kind::Bool ? QString()
                                                       : setting.label,
                   setting.kind == Setting::Kind::Font
                       ? withFontButton(static_cast<QLineEdit*>(field.widget))
                       : field.widget);
      field.widget->setToolTip(setting.tooltip);

      field.fallback = readSetting(defaults, setting).value_or(QString());

      // What is in effect now. The managed file wins over the user's own
      // config, so it is also what the dialog is editing.
      QString current = m_settings.contains(setting.key)
                            ? m_settings.value(setting.key)
                            : readSetting(config, setting).value_or(QString());
      setValue(field, current);
      field.initial = valueOf(field);

      const qsizetype index = m_fields.size();
      connectChanged(field.widget, [this, index]() {
        m_fields[index].reset = false;
        updateButtons();
      });
      m_fields.append(field);
    }

    auto* item = new KPageWidgetItem(widget, page.name);
    item->setHeader(page.header);
    item->setIcon(QIcon::fromTheme(page.icon));
    addPage(item);
  }

  // The text field with a button that lists the installed monospaced fonts.
  QWidget* withFontButton(QLineEdit* edit) {
    auto* row = new QWidget;
    auto* layout = new QHBoxLayout(row);
    layout->setContentsMargins(0, 0, 0, 0);
    layout->addWidget(edit, 1);
    auto* choose = new QPushButton(QIcon::fromTheme(QStringLiteral("font")),
                                   i18n("Choose…"));
    choose->setObjectName(QStringLiteral("qhostty-kde-choose-font"));
    layout->addWidget(choose);
    connect(choose, &QPushButton::clicked, this, [this, edit]() {
      if (const QString family = chooseFontFamily(edit->text());
          !family.isEmpty()) {
        edit->setText(family);
        emit edit->textEdited(family);
      }
    });
    return row;
  }

  // Terminals want fixed-width fonts, so those are all the list shows.
  QString chooseFontFamily(const QString& current) {
    QDialog picker(this);
    picker.setWindowTitle(i18n("Select Font"));
    auto* layout = new QVBoxLayout(&picker);
    auto* chooser = new KFontChooser(KFontChooser::FixedFontsOnly, &picker);
    // Only the family is saved; the size has its own setting.
    chooser->enableColumn(KFontChooser::StyleList | KFontChooser::SizeList,
                          false);
    if (!current.isEmpty()) {
      chooser->setFont(QFont(current), true);
    }
    layout->addWidget(chooser);
    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok |
                                         QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, &picker, &QDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, &picker, &QDialog::reject);
    layout->addWidget(buttons);
    return picker.exec() == QDialog::Accepted ? chooser->font().family()
                                              : QString();
  }

  static QWidget* makeWidget(const Setting& setting) {
    switch (setting.kind) {
      case Setting::Kind::Bool:
        return new QCheckBox(setting.label);
      case Setting::Kind::Choice: {
        auto* box = new QComboBox;
        for (const Setting::Choice& choice : setting.choices) {
          box->addItem(choice.label, choice.value);
        }
        return box;
      }
      case Setting::Kind::Real: {
        auto* spin = new QDoubleSpinBox;
        spin->setRange(setting.minimum, setting.maximum);
        spin->setSingleStep(setting.step);
        spin->setDecimals(setting.decimals);
        spin->setSuffix(setting.suffix);
        return spin;
      }
      case Setting::Kind::Size:
        return new SizeEdit(QStringLiteral("qhostty-kde-setting-") +
                            setting.key);
      case Setting::Kind::Font:
      case Setting::Kind::Text: {
        auto* edit = new QLineEdit;
        edit->setPlaceholderText(setting.placeholder);
        edit->setClearButtonEnabled(true);
        return edit;
      }
    }
    return nullptr;
  }

  template <typename Callback>
  static void connectChanged(QWidget* widget, Callback callback) {
    if (auto* check = qobject_cast<QCheckBox*>(widget)) {
      QObject::connect(check, &QCheckBox::toggled, widget, callback);
    } else if (auto* box = qobject_cast<QComboBox*>(widget)) {
      QObject::connect(box, &QComboBox::currentIndexChanged, widget, callback);
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(widget)) {
      QObject::connect(spin, &QDoubleSpinBox::valueChanged, widget, callback);
    } else if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
      QObject::connect(edit, &QLineEdit::textEdited, widget, callback);
    } else if (auto* size = dynamic_cast<SizeEdit*>(widget)) {
      size->onChanged(callback);
    }
  }

  static QString valueOf(const Field& field) {
    if (auto* check = qobject_cast<QCheckBox*>(field.widget)) {
      return check->isChecked() ? QStringLiteral("true")
                                : QStringLiteral("false");
    }
    if (auto* box = qobject_cast<QComboBox*>(field.widget)) {
      return box->currentData().toString();
    }
    if (auto* spin = qobject_cast<QDoubleSpinBox*>(field.widget)) {
      return QString::number(spin->value(), 'g', 6);
    }
    if (auto* edit = qobject_cast<QLineEdit*>(field.widget)) {
      return edit->text().trimmed();
    }
    if (auto* size = dynamic_cast<SizeEdit*>(field.widget)) {
      return size->value();
    }
    return {};
  }

  static void setValue(const Field& field, const QString& value) {
    const QSignalBlocker blocker(field.widget);
    if (auto* check = qobject_cast<QCheckBox*>(field.widget)) {
      check->setChecked(value == QStringLiteral("true"));
    } else if (auto* box = qobject_cast<QComboBox*>(field.widget)) {
      int index = box->findData(value);
      if (index < 0 && !value.isEmpty()) {
        // A value the dialog has no entry for, such as one from a newer
        // Ghostty. Showing it keeps it from being replaced by accident.
        box->addItem(value, value);
        index = box->count() - 1;
      }
      box->setCurrentIndex(index);
    } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(field.widget)) {
      bool ok = false;
      const double number = value.toDouble(&ok);
      if (ok) {
        spin->setValue(number);
      }
    } else if (auto* edit = qobject_cast<QLineEdit*>(field.widget)) {
      edit->setText(value);
    } else if (auto* size = dynamic_cast<SizeEdit*>(field.widget)) {
      size->setValue(value);
    }
  }

  void restoreDefaults() {
    for (Field& field : m_fields) {
      setValue(field, field.fallback);
      field.reset = true;
    }
    // Without overrides, shortcuts are whatever the configuration gives.
    for (const ShortcutRow& row : m_shortcuts) {
      setShortcut(row, row.base);
    }
    updateButtons();
  }

  void updateButtons() {
    bool modified = false;
    for (const Field& field : m_fields) {
      if (field.reset ? m_settings.contains(field.setting.key)
                      : valueOf(field) != field.initial) {
        modified = true;
        break;
      }
    }
    for (const ShortcutRow& row : m_shortcuts) {
      modified = modified || shortcutOf(row) != row.initial;
    }
    if (QPushButton* button = buttonBox()->button(QDialogButtonBox::Apply)) {
      button->setEnabled(modified);
    }
  }

  TabStripContext m_context;
  ManagedSettings m_settings;
  QList<Field> m_fields;
  QList<ShortcutRow> m_shortcuts;
};

}  // namespace

void showSettingsDialog(QWidget* parent, const TabStripContext& context) {
  static QPointer<SettingsDialog> dialog;
  if (dialog) {
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
    return;
  }
  dialog = new SettingsDialog(context, parent != nullptr ? parent->window()
                                                         : nullptr);
  dialog->setModal(false);
  dialog->show();
}

}  // namespace qhosttykde

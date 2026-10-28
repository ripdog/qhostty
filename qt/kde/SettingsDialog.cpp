#include "SettingsDialog.h"

#include "ManagedSettings.h"
#include "SettingsSchema.h"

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
#include <QIcon>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

namespace qhosttykde {

namespace {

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
      ghostty_config_finalize(defaults);
    }

    for (const SettingsPage& page : settingsPages()) {
      addSettingsPage(page, config, defaults);
    }
    if (defaults != nullptr) {
      ghostty_config_free(defaults);
    }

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
    connect(this, &QDialog::accepted, this, [this]() { apply(); });
    updateButtons();
    resize(sizeHint().expandedTo(QSize(640, 420)));
  }

  // Writes what changed to the settings file and reloads. Returns false if
  // the file could not be written.
  bool apply() {
    bool changed = false;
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

    if (changed) {
      QString error;
      if (!m_settings.save(&error)) {
        KMessageBox::error(this,
                           i18n("The settings could not be saved to %1: %2",
                                m_settings.path(), error));
        return false;
      }
      if (m_context.runBinding) {
        m_context.runBinding(QStringLiteral("reload_config"));
      }
    }

    for (Field& field : m_fields) {
      field.initial = valueOf(field);
      field.reset = false;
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
                   field.widget);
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
    }
  }

  void restoreDefaults() {
    for (Field& field : m_fields) {
      setValue(field, field.fallback);
      field.reset = true;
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
    if (QPushButton* button = buttonBox()->button(QDialogButtonBox::Apply)) {
      button->setEnabled(modified);
    }
  }

  TabStripContext m_context;
  ManagedSettings m_settings;
  QList<Field> m_fields;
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

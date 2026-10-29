#include "SettingsDialog.h"

#include "ManagedSettings.h"
#include "Profiles.h"
#include "SettingFields.h"
#include "SettingsSchema.h"
#include "ShortcutSettings.h"

#include <KFontChooser>
#include <KKeySequenceWidget>
#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>
#include <KPageDialog>
#include <KPageWidgetModel>
#include <KStandardGuiItem>

#include <QCheckBox>
#include <QComboBox>
#include <QDialogButtonBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QIcon>
#include <QInputDialog>
#include <QListWidget>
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
    m_local.load();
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
    addProfilesPage();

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
    bool localChanged = false;
    if (!shortcutsValid()) {
      return false;
    }
    for (Field& field : m_fields) {
      const QString& key = field.setting.key;
      ManagedSettings& store = storeFor(field.setting);
      bool& flag = field.setting.local ? localChanged : changed;
      if (field.reset) {
        if (store.contains(key)) {
          store.remove(key);
          flag = true;
        }
      } else {
        const QString value = settingValue(field.widget);
        if (value == field.initial) {
          continue;
        }
        if (value.isEmpty()) {
          store.remove(key);
        } else {
          store.set(key, value);
        }
        flag = true;
      }
    }

    bool shortcutsChanged = false;
    for (const ShortcutRow& row : m_shortcuts) {
      shortcutsChanged = shortcutsChanged || shortcutOf(row) != row.initial;
    }

    if (localChanged) {
      QString error;
      if (!m_local.save(&error)) {
        KMessageBox::error(this,
                           i18n("The settings could not be saved to %1: %2",
                                m_local.path(), error));
        return false;
      }
      refreshTrayIcon();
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
      field.initial = settingValue(field.widget);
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

  // Profiles are saved as soon as they are changed: they are files of their
  // own, not part of what Apply writes.
  void addProfilesPage() {
    auto* widget = new QWidget(this);
    auto* column = new QVBoxLayout(widget);
    column->setContentsMargins(0, 0, 0, 0);

    auto* notice = new KMessageWidget(
        i18n("A profile is a set of options for a terminal: its command, "
             "directory, font and colours. Open a tab with one from the arrow "
             "beside the new tab button, or switch a running terminal from "
             "its context menu. Changes to the list are saved immediately."),
        widget);
    notice->setMessageType(KMessageWidget::Information);
    notice->setCloseButtonVisible(false);
    notice->setWordWrap(true);
    column->addWidget(notice);

    auto* row = new QHBoxLayout;
    column->addLayout(row, 1);
    m_profileList = new QListWidget;
    m_profileList->setObjectName(QStringLiteral("qhostty-kde-profile-list"));
    row->addWidget(m_profileList, 1);

    auto* buttons = new QVBoxLayout;
    row->addLayout(buttons);
    const auto addButton = [&](const char* name, const QString& text,
                               const QString& icon) {
      auto* button = new QPushButton(QIcon::fromTheme(icon), text);
      button->setObjectName(QLatin1String(name));
      buttons->addWidget(button);
      return button;
    };
    auto* create = addButton("qhostty-kde-profile-new", i18n("New…"),
                             QStringLiteral("list-add"));
    m_profileEdit = addButton("qhostty-kde-profile-edit", i18n("Edit…"),
                              QStringLiteral("document-edit"));
    m_profileRename = addButton("qhostty-kde-profile-rename", i18n("Rename…"),
                                QStringLiteral("edit-rename"));
    m_profileDelete = addButton("qhostty-kde-profile-delete", i18n("Delete"),
                                QStringLiteral("edit-delete"));
    buttons->addStretch();

    connect(create, &QPushButton::clicked, this, [this]() {
      const QString name = askProfileName(i18n("New Profile"), QString());
      QString error;
      if (name.isEmpty()) {
        return;
      }
      if (!createProfile(name, &error)) {
        KMessageBox::error(this, i18n("The profile could not be created: %1",
                                      error));
        return;
      }
      refreshProfiles(name);
      showProfileEditor(this, name, m_context);
    });
    connect(m_profileEdit, &QPushButton::clicked, this, [this]() {
      showProfileEditor(this, selectedProfile(), m_context);
    });
    connect(m_profileList, &QListWidget::itemDoubleClicked, this,
            [this]() { showProfileEditor(this, selectedProfile(), m_context); });
    connect(m_profileRename, &QPushButton::clicked, this, [this]() {
      const QString from = selectedProfile();
      const QString to = askProfileName(i18n("Rename Profile"), from);
      QString error;
      if (to.isEmpty() || to == from) {
        return;
      }
      if (!renameProfile(from, to, &error)) {
        KMessageBox::error(this, i18n("The profile could not be renamed: %1",
                                      error));
        return;
      }
      refreshProfiles(to);
    });
    connect(m_profileDelete, &QPushButton::clicked, this, [this]() {
      const QString name = selectedProfile();
      if (KMessageBox::warningContinueCancel(
              this, i18n("Delete the profile “%1”? Terminals using it keep "
                         "running with the default settings after the next "
                         "reload.", name),
              i18n("Delete Profile"), KStandardGuiItem::del()) !=
          KMessageBox::Continue) {
        return;
      }
      QString error;
      if (!removeProfile(name, &error)) {
        KMessageBox::error(this, i18n("The profile could not be deleted: %1",
                                      error));
        return;
      }
      refreshProfiles();
    });
    connect(m_profileList, &QListWidget::currentRowChanged, this,
            [this]() { updateProfileButtons(); });

    m_profilesItem = new KPageWidgetItem(widget, i18n("Profiles"));
    m_profilesItem->setHeader(i18n("Profiles"));
    m_profilesItem->setIcon(QIcon::fromTheme(QStringLiteral("configure")));
    addPage(m_profilesItem);
    refreshProfiles();
  }

  QString askProfileName(const QString& title, const QString& current) {
    for (;;) {
      bool ok = false;
      const QString name = QInputDialog::getText(
          this, title, i18n("Profile name:"), QLineEdit::Normal, current, &ok)
                               .trimmed();
      if (!ok) {
        return {};
      }
      if (validProfileName(name)) {
        return name;
      }
      KMessageBox::error(this, i18n("A profile name cannot be empty, hold a "
                                    "slash or start with a dot."));
    }
  }

  QString selectedProfile() const {
    const QListWidgetItem* item = m_profileList->currentItem();
    return item != nullptr ? item->text() : QString();
  }

  void refreshProfiles(const QString& select = {}) {
    m_profileList->clear();
    for (const QString& name : profileNames()) {
      m_profileList->addItem(name);
      if (name == select) {
        m_profileList->setCurrentRow(m_profileList->count() - 1);
      }
    }
    if (m_profileList->currentRow() < 0 && m_profileList->count() > 0) {
      m_profileList->setCurrentRow(0);
    }
    updateProfileButtons();
  }

  void updateProfileButtons() {
    const bool selected = m_profileList->currentItem() != nullptr;
    m_profileEdit->setEnabled(selected);
    m_profileRename->setEnabled(selected);
    m_profileDelete->setEnabled(selected);
  }

public:
  void showPage(const QString& page) {
    if (page == profilesPage && m_profilesItem != nullptr) {
      setCurrentPage(m_profilesItem);
    }
  }

private:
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
      field.widget = createSettingWidget(setting);
      field.widget->setObjectName(QStringLiteral("qhostty-kde-setting-") +
                                  setting.key);
      form->addRow(setting.kind == Setting::Kind::Bool ? QString()
                                                       : setting.label,
                   settingRowWidget(setting, field.widget, this));
      field.widget->setToolTip(setting.tooltip);

      field.fallback = setting.local
                           ? setting.localDefault
                           : readSetting(defaults, setting).value_or(QString());

      // What is in effect now. The managed file wins over the user's own
      // config, so it is also what the dialog is editing.
      QString current =
          storeFor(setting).contains(setting.key)
              ? storeFor(setting).value(setting.key)
          : setting.local ? setting.localDefault
                          : readSetting(config, setting).value_or(QString());
      setSettingValue(field.widget, current);
      field.initial = settingValue(field.widget);

      const qsizetype index = m_fields.size();
      onSettingChanged(field.widget, [this, index]() {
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

  void restoreDefaults() {
    for (Field& field : m_fields) {
      setSettingValue(field.widget, field.fallback);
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
      if (field.reset ? storeFor(field.setting).contains(field.setting.key)
                      : settingValue(field.widget) != field.initial) {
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
  ManagedSettings& storeFor(const Setting& setting) {
    return setting.local ? m_local : m_settings;
  }

  ManagedSettings m_settings;
  ManagedSettings m_local{localSettingsPath()};
  QList<Field> m_fields;
  QList<ShortcutRow> m_shortcuts;
  KPageWidgetItem* m_profilesItem = nullptr;
  QListWidget* m_profileList = nullptr;
  QPushButton* m_profileEdit = nullptr;
  QPushButton* m_profileRename = nullptr;
  QPushButton* m_profileDelete = nullptr;
};

}  // namespace

void showSettingsDialog(QWidget* parent,
                        const TabStripContext& context,
                        const QString& page) {
  static QPointer<SettingsDialog> dialog;
  if (dialog) {
    dialog->showPage(page);
    dialog->show();
    dialog->raise();
    dialog->activateWindow();
    return;
  }
  dialog = new SettingsDialog(context, parent != nullptr ? parent->window()
                                                         : nullptr);
  dialog->setModal(false);
  dialog->showPage(page);
  dialog->show();
}

}  // namespace qhosttykde

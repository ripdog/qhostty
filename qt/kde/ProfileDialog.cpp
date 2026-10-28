#include "Profiles.h"

#include "ManagedSettings.h"
#include "SettingFields.h"
#include "SettingsSchema.h"

#include <KLocalizedString>
#include <KMessageBox>
#include <KMessageWidget>

#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLineEdit>
#include <QPointer>
#include <QVBoxLayout>

namespace qhosttykde {

namespace {

struct Field {
  Setting setting;
  QWidget* widget = nullptr;
  QString initial;
};

class ProfileDialog : public QDialog {
 public:
  ProfileDialog(const QString& name,
                const TabStripContext& context,
                QWidget* parent)
      : QDialog(parent),
        m_name(name),
        m_context(context),
        m_settings(profilePath(name)) {
    setObjectName(QStringLiteral("qhostty-kde-profile-editor"));
    setWindowTitle(i18n("Edit Profile “%1”", name));
    setAttribute(Qt::WA_DeleteOnClose);
    m_settings.load();

    auto* column = new QVBoxLayout(this);
    auto* notice = new KMessageWidget(
        i18n("A profile changes only the options set here. Everything else "
             "comes from your Ghostty config and the main settings. The "
             "command and working directory apply to new tabs; the other "
             "options also apply to a running terminal you switch to this "
             "profile."),
        this);
    notice->setMessageType(KMessageWidget::Information);
    notice->setCloseButtonVisible(false);
    notice->setWordWrap(true);
    column->addWidget(notice);

    auto* form = new QFormLayout;
    column->addLayout(form);

    ghostty_config_t config = context.config ? context.config() : nullptr;
    for (const Setting& setting : profileSettings()) {
      Field field;
      field.setting = setting;
      field.widget = createSettingWidget(setting);
      field.widget->setObjectName(QStringLiteral("qhostty-kde-profile-") +
                                  setting.key);
      field.widget->setToolTip(setting.tooltip);
      form->addRow(setting.kind == Setting::Kind::Bool ? QString()
                                                       : setting.label,
                   setting.kind == Setting::Kind::Font
                       ? withFontButton(static_cast<QLineEdit*>(field.widget),
                                        this)
                       : field.widget);
      // The profile's own value, or what it would inherit.
      setSettingValue(field.widget,
                      m_settings.contains(setting.key)
                          ? m_settings.value(setting.key)
                          : readSetting(config, setting).value_or(QString()));
      field.initial = settingValue(field.widget);
      m_fields.append(field);
    }

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Ok |
                                         QDialogButtonBox::Cancel);
    connect(buttons, &QDialogButtonBox::accepted, this, &ProfileDialog::accept);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    column->addWidget(buttons);
    resize(sizeHint().expandedTo(QSize(520, 0)));
  }

  void accept() override {
    bool changed = false;
    for (const Field& field : m_fields) {
      const QString value = settingValue(field.widget);
      if (value == field.initial) {
        continue;
      }
      if (value.isEmpty()) {
        m_settings.remove(field.setting.key);
      } else {
        m_settings.set(field.setting.key, value);
      }
      changed = true;
    }
    if (changed) {
      QString error;
      if (!m_settings.save(&error)) {
        KMessageBox::error(this, i18n("The profile could not be saved to "
                                      "%1: %2",
                                      m_settings.path(), error));
        return;
      }
      if (m_context.runBinding) {
        m_context.runBinding(QStringLiteral("reload_config"));
      }
    }
    QDialog::accept();
  }

 private:
  QString m_name;
  TabStripContext m_context;
  ManagedSettings m_settings;
  QList<Field> m_fields;
};

}  // namespace

void showProfileEditor(QWidget* parent,
                       const QString& name,
                       const TabStripContext& context) {
  if (!validProfileName(name)) {
    return;
  }
  auto* dialog = new ProfileDialog(
      name, context, parent != nullptr ? parent->window() : nullptr);
  dialog->setModal(false);
  dialog->show();
}

}  // namespace qhosttykde

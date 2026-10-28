#include "SettingFields.h"

#include <KFontChooser>

#include <QCheckBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QHBoxLayout>
#include <QIcon>
#include <QLineEdit>
#include <QPushButton>
#include <QVBoxLayout>

namespace qhosttykde {

namespace {

// Terminals want fixed-width fonts, so those are all the list shows.
QString chooseFontFamily(QWidget* parent, const QString& current) {
  QDialog picker(parent);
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
  auto* buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &picker,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &picker,
                   &QDialog::reject);
  layout->addWidget(buttons);
  return picker.exec() == QDialog::Accepted ? chooser->font().family()
                                            : QString();
}

}  // namespace

QWidget* withFontButton(QLineEdit* edit, QWidget* dialogParent) {
  auto* row = new QWidget;
  auto* layout = new QHBoxLayout(row);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(edit, 1);
  auto* choose = new QPushButton(QIcon::fromTheme(QStringLiteral("font")),
                                 i18n("Choose…"));
  choose->setObjectName(QStringLiteral("qhostty-kde-choose-font"));
  layout->addWidget(choose);
  QObject::connect(choose, &QPushButton::clicked, dialogParent,
                   [dialogParent, edit]() {
                     if (const QString family =
                             chooseFontFamily(dialogParent, edit->text());
                         !family.isEmpty()) {
                       edit->setText(family);
                       emit edit->textEdited(family);
                     }
                   });
  return row;
}

QWidget* createSettingWidget(const Setting& setting) {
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
      return new SizeEdit(QStringLiteral("qhostty-kde-setting-") + setting.key);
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

void onSettingChanged(QWidget* widget, std::function<void()> callback) {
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

QString settingValue(const QWidget* widget) {
  if (auto* check = qobject_cast<const QCheckBox*>(widget)) {
    return check->isChecked() ? QStringLiteral("true")
                              : QStringLiteral("false");
  }
  if (auto* box = qobject_cast<const QComboBox*>(widget)) {
    return box->currentData().toString();
  }
  if (auto* spin = qobject_cast<const QDoubleSpinBox*>(widget)) {
    return QString::number(spin->value(), 'g', 6);
  }
  if (auto* edit = qobject_cast<const QLineEdit*>(widget)) {
    return edit->text().trimmed();
  }
  if (auto* size = dynamic_cast<const SizeEdit*>(widget)) {
    return size->value();
  }
  return {};
}

void setSettingValue(QWidget* widget, const QString& value) {
  const QSignalBlocker blocker(widget);
  if (auto* check = qobject_cast<QCheckBox*>(widget)) {
    check->setChecked(value == QStringLiteral("true"));
  } else if (auto* box = qobject_cast<QComboBox*>(widget)) {
    int index = box->findData(value);
    if (index < 0 && !value.isEmpty()) {
      // A value the dialog has no entry for, such as one from a newer
      // Ghostty. Showing it keeps it from being replaced by accident.
      box->addItem(value, value);
      index = box->count() - 1;
    }
    box->setCurrentIndex(index);
  } else if (auto* spin = qobject_cast<QDoubleSpinBox*>(widget)) {
    bool ok = false;
    const double number = value.toDouble(&ok);
    if (ok) {
      spin->setValue(number);
    }
  } else if (auto* edit = qobject_cast<QLineEdit*>(widget)) {
    edit->setText(value);
  } else if (auto* size = dynamic_cast<SizeEdit*>(widget)) {
    size->setValue(value);
  }
}

}  // namespace qhosttykde

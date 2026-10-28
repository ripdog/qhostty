#include "SettingFields.h"

#include <KFontChooser>

#include <QCheckBox>
#include <QDir>
#include <QFile>
#include <QLabel>
#include <QListWidget>
#include <QColor>
#include <QPainter>
#include <QSet>
#include <QStandardPaths>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFontDatabase>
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

// A theme file is Ghostty config lines; only the colours matter here.
struct ThemeColors {
  QColor background = Qt::black;
  QColor foreground = Qt::white;
  QColor palette[16];
};

QStringList themeDirectories() {
  QStringList dirs;
  if (const QByteArray env = qgetenv("GHOSTTY_RESOURCES_DIR"); !env.isEmpty()) {
    dirs << QString::fromLocal8Bit(env) + QStringLiteral("/themes");
  }
  // The user's own themes come first so they shadow a bundled one.
  dirs << QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) +
              QStringLiteral("/ghostty/themes");
  for (const QString& dir : QStandardPaths::standardLocations(
           QStandardPaths::GenericDataLocation)) {
    dirs << dir + QStringLiteral("/ghostty/themes");
  }
  return dirs;
}

QString themePath(const QString& name) {
  if (name.isEmpty() || name.contains(QLatin1Char('/'))) {
    return {};
  }
  for (const QString& dir : themeDirectories()) {
    const QString path = dir + QLatin1Char('/') + name;
    if (QFile::exists(path)) {
      return path;
    }
  }
  return {};
}

ThemeColors readTheme(const QString& path) {
  ThemeColors colors;
  QFile file(path);
  if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
    return colors;
  }
  while (!file.atEnd()) {
    const QString line = QString::fromUtf8(file.readLine()).trimmed();
    const qsizetype equals = line.indexOf(QLatin1Char('='));
    if (equals < 0 || line.startsWith(QLatin1Char('#'))) {
      continue;
    }
    const QString key = line.left(equals).trimmed();
    const QString value = line.mid(equals + 1).trimmed();
    if (key == QLatin1String("background")) {
      colors.background = QColor(value);
    } else if (key == QLatin1String("foreground")) {
      colors.foreground = QColor(value);
    } else if (key == QLatin1String("palette")) {
      // palette = 4=#89b4fa
      const int index = value.section(QLatin1Char('='), 0, 0).toInt();
      if (index >= 0 && index < 16) {
        colors.palette[index] = QColor(value.section(QLatin1Char('='), 1));
      }
    }
  }
  return colors;
}

// A few lines of text in the theme's colours, over its sixteen colours.
class ThemePreview : public QWidget {
 public:
  ThemePreview() {
    setMinimumSize(280, 130);
    setObjectName(QStringLiteral("qhostty-kde-theme-preview"));
  }

  void setTheme(const QString& path) {
    m_colors = path.isEmpty() ? ThemeColors() : readTheme(path);
    update();
  }

 protected:
  void paintEvent(QPaintEvent*) override {
    QPainter painter(this);
    painter.fillRect(rect(), m_colors.background);
    painter.setPen(m_colors.foreground);
    painter.setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    const int line = painter.fontMetrics().height();
    painter.drawText(10, 10 + line, QStringLiteral("$ ls --color"));
    painter.drawText(10, 10 + 2 * line, QStringLiteral("The quick brown fox"));
    const int size = (width() - 20) / 8;
    for (int index = 0; index < 16; ++index) {
      painter.fillRect(10 + (index % 8) * size,
                       height() - 10 - 2 * size + (index / 8) * size, size,
                       size, m_colors.palette[index]);
    }
  }

 private:
  ThemeColors m_colors;
};

QString chooseTheme(QWidget* parent, const QString& current) {
  QDialog picker(parent);
  picker.setWindowTitle(i18n("Select Color Theme"));
  picker.setObjectName(QStringLiteral("qhostty-kde-theme-picker"));
  auto* layout = new QVBoxLayout(&picker);
  auto* search = new QLineEdit;
  search->setObjectName(QStringLiteral("qhostty-kde-theme-search"));
  search->setPlaceholderText(i18n("Search themes"));
  search->setClearButtonEnabled(true);
  layout->addWidget(search);
  auto* list = new QListWidget;
  list->setObjectName(QStringLiteral("qhostty-kde-theme-list"));
  list->addItems(themeNames());
  layout->addWidget(list, 1);
  auto* preview = new ThemePreview;
  layout->addWidget(preview);

  QObject::connect(search, &QLineEdit::textChanged, list,
                   [list](const QString& text) {
                     for (int row = 0; row < list->count(); ++row) {
                       list->item(row)->setHidden(!list->item(row)->text().contains(
                           text, Qt::CaseInsensitive));
                     }
                   });
  QObject::connect(list, &QListWidget::currentItemChanged, preview,
                   [preview](QListWidgetItem* item) {
                     preview->setTheme(item != nullptr ? themePath(item->text())
                                                       : QString());
                   });
  QObject::connect(list, &QListWidget::itemDoubleClicked, &picker,
                   &QDialog::accept);
  const auto matches = list->findItems(current, Qt::MatchExactly);
  if (!matches.isEmpty()) {
    list->setCurrentItem(matches.first());
  }

  auto* buttons =
      new QDialogButtonBox(QDialogButtonBox::Ok | QDialogButtonBox::Cancel);
  QObject::connect(buttons, &QDialogButtonBox::accepted, &picker,
                   &QDialog::accept);
  QObject::connect(buttons, &QDialogButtonBox::rejected, &picker,
                   &QDialog::reject);
  layout->addWidget(buttons);
  picker.resize(400, 520);
  return picker.exec() == QDialog::Accepted && list->currentItem() != nullptr
             ? list->currentItem()->text()
             : QString();
}

}  // namespace

QStringList themeNames() {
  QSet<QString> names;
  for (const QString& dir : themeDirectories()) {
    const QStringList files =
        QDir(dir).entryList(QDir::Files | QDir::NoDotAndDotDot);
    names.unite(QSet<QString>(files.begin(), files.end()));
  }
  QStringList sorted(names.begin(), names.end());
  sorted.sort(Qt::CaseInsensitive);
  return sorted;
}

QWidget* withThemeButton(QLineEdit* edit, QWidget* dialogParent) {
  auto* row = new QWidget;
  auto* layout = new QHBoxLayout(row);
  layout->setContentsMargins(0, 0, 0, 0);
  layout->addWidget(edit, 1);
  auto* choose = new QPushButton(
      QIcon::fromTheme(QStringLiteral("preferences-desktop-color")),
      i18n("Choose…"));
  choose->setObjectName(QStringLiteral("qhostty-kde-choose-theme"));
  layout->addWidget(choose);
  QObject::connect(choose, &QPushButton::clicked, dialogParent,
                   [dialogParent, edit]() {
                     if (const QString name =
                             chooseTheme(dialogParent, edit->text());
                         !name.isEmpty()) {
                       edit->setText(name);
                       emit edit->textEdited(name);
                     }
                   });
  return row;
}

QWidget* settingRowWidget(const Setting& setting,
                          QWidget* widget,
                          QWidget* dialogParent) {
  switch (setting.kind) {
    case Setting::Kind::Font:
      return withFontButton(static_cast<QLineEdit*>(widget), dialogParent);
    case Setting::Kind::Theme:
      return withThemeButton(static_cast<QLineEdit*>(widget), dialogParent);
    default:
      return widget;
  }
}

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
    case Setting::Kind::Theme:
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

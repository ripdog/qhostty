#pragma once

#include "SettingsSchema.h"

#include <KLocalizedString>

#include <QComboBox>
#include <QDoubleSpinBox>
#include <QGridLayout>
#include <QLabel>
#include <QSignalBlocker>
#include <QWidget>

#include <functional>

class QLineEdit;

namespace qhosttykde {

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

// The widgets the settings dialog and the profile editor build their forms
// from. A widget edits one Setting and reads and writes its value in the
// `key = value` spelling.
QWidget* createSettingWidget(const Setting& setting);
[[nodiscard]] QString settingValue(const QWidget* widget);
void setSettingValue(QWidget* widget, const QString& value);
void onSettingChanged(QWidget* widget, std::function<void()> callback);

// The text field with a button that lists the installed monospaced fonts.
QWidget* withFontButton(QLineEdit* edit, QWidget* dialogParent);

// The text field with a button that opens a list of Ghostty colour themes.
QWidget* withThemeButton(QLineEdit* edit, QWidget* dialogParent);

// What goes in a form row for a setting: its widget, with the picker button
// for the kinds that have one.
QWidget* settingRowWidget(const Setting& setting,
                          QWidget* widget,
                          QWidget* dialogParent);

// The names of the colour themes Ghostty can find, sorted. Exposed for tests.
QStringList themeNames();

}  // namespace qhosttykde

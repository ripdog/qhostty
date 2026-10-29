#include "TabMonitor.h"

#include "KdeHooks.h"

#include <KLocalizedString>

#include <QIcon>
#include <QPalette>
#include <QStackedWidget>
#include <QTabBar>
#include <QTimer>

namespace qhosttykde {

namespace {

int g_silenceMs = defaultSilenceMs;

const char* const silenceTimerName = "qhostty-kde-silence-timer";

// A terminal sits somewhere under the stack's page for its tab.
QWidget* pageOf(QWidget* widget) {
  for (; widget != nullptr; widget = widget->parentWidget()) {
    if (qobject_cast<QStackedWidget*>(widget->parentWidget()) != nullptr) {
      return widget;
    }
  }
  return nullptr;
}

QTabBar* tabBarOf(QWidget* page) {
  return page->window()->findChild<QTabBar*>(QStringLiteral("qhostty-tabs"));
}

QString attention(const QWidget* page) {
  return page->property(tabAttentionProperty).toString();
}

void setAttention(QTabBar* tabBar,
                  int index,
                  QWidget* page,
                  const QString& kind) {
  page->setProperty(tabAttentionProperty, kind);
  updateTabIcon(tabBar, index, page);
}

void raise(QTabBar* tabBar,
           int index,
           QWidget* page,
           const QString& kind) {
  setAttention(tabBar, index, page, kind);
  const bool silence = kind == QLatin1String("silence");
  const QString name = tabBar->tabText(index);
  notify(silence ? NotificationEvent::Silence : NotificationEvent::Activity,
         silence ? i18n("Silence in %1", name) : i18n("Activity in %1", name),
         silence ? i18n("The terminal has been quiet for a while.")
                 : i18n("There is new output in the terminal."));
}

QTimer* silenceTimer(QWidget* page) {
  return page->findChild<QTimer*>(QLatin1String(silenceTimerName),
                                  Qt::FindDirectChildrenOnly);
}

void startSilenceTimer(QWidget* page) {
  QTimer* timer = silenceTimer(page);
  if (timer == nullptr) {
    timer = new QTimer(page);
    timer->setObjectName(QLatin1String(silenceTimerName));
    timer->setSingleShot(true);
    QObject::connect(timer, &QTimer::timeout, page, [page]() {
      auto* stack = qobject_cast<QStackedWidget*>(page->parentWidget());
      QTabBar* tabBar = tabBarOf(page);
      if (stack == nullptr || tabBar == nullptr ||
          !page->property(monitorSilenceProperty).toBool()) {
        return;
      }
      const int index = stack->indexOf(page);
      // The current tab is being looked at, so only the notification is
      // worth raising.
      if (stack->currentIndex() == index) {
        notify(NotificationEvent::Silence,
               i18n("Silence in %1", tabBar->tabText(index)),
               i18n("The terminal has been quiet for a while."));
        return;
      }
      raise(tabBar, index, page, QStringLiteral("silence"));
    });
  }
  timer->start(g_silenceMs);
}

}  // namespace

void setSilenceInterval(int ms) {
  g_silenceMs = ms;
}

void updateTabIcon(QTabBar* tabBar, int index, QWidget* page) {
  if (index < 0 || index >= tabBar->count()) {
    return;
  }
  const QString kind = attention(page);
  QIcon icon;
  QColor color;
  if (page->property(preventClosingProperty).toBool()) {
    icon = QIcon::fromTheme(QStringLiteral("object-locked"));
  } else if (!kind.isEmpty()) {
    icon = QIcon::fromTheme(kind == QLatin1String("silence")
                                ? QStringLiteral("user-idle")
                                : QStringLiteral("dialog-information"));
  }
  if (!kind.isEmpty()) {
    color = tabBar->palette().color(QPalette::Link);
  }
  tabBar->setTabIcon(index, icon);
  // An invalid colour restores the default.
  tabBar->setTabTextColor(index, color);
}

void watchCurrentTab(QTabBar* tabBar) {
  QObject::connect(tabBar, &QTabBar::currentChanged, tabBar, [tabBar](int index) {
    auto* stack = tabBar->window()->findChild<QStackedWidget*>();
    QWidget* page = stack != nullptr ? stack->widget(index) : nullptr;
    if (page != nullptr && !attention(page).isEmpty()) {
      setAttention(tabBar, index, page, QString());
    }
  });
}

void setMonitorActivity(QTabBar* tabBar, int index, QWidget* page, bool on) {
  page->setProperty(monitorActivityProperty, on);
  if (!on && attention(page) == QLatin1String("activity")) {
    setAttention(tabBar, index, page, QString());
  }
}

void setMonitorSilence(QTabBar* tabBar, int index, QWidget* page, bool on) {
  page->setProperty(monitorSilenceProperty, on);
  if (on) {
    // Counting starts now, in case the program never writes again.
    startSilenceTimer(page);
    return;
  }
  if (QTimer* timer = silenceTimer(page)) {
    timer->stop();
  }
  if (attention(page) == QLatin1String("silence")) {
    setAttention(tabBar, index, page, QString());
  }
}

void terminalOutput(QWidget* terminal) {
  QWidget* page = pageOf(terminal);
  if (page == nullptr) {
    return;
  }
  const bool activity = page->property(monitorActivityProperty).toBool();
  const bool silence = page->property(monitorSilenceProperty).toBool();
  if (!activity && !silence) {
    return;
  }
  auto* stack = qobject_cast<QStackedWidget*>(page->parentWidget());
  QTabBar* tabBar = tabBarOf(page);
  if (tabBar == nullptr) {
    return;
  }
  const int index = stack->indexOf(page);

  if (silence) {
    // Output ends a silence, and the quiet period starts over.
    if (attention(page) == QLatin1String("silence")) {
      setAttention(tabBar, index, page, QString());
    }
    startSilenceTimer(page);
  }
  // One marker per visit: the tab is only raised again after being viewed.
  if (activity && stack->currentIndex() != index && attention(page).isEmpty()) {
    raise(tabBar, index, page, QStringLiteral("activity"));
  }
}

}  // namespace qhosttykde

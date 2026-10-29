#pragma once

#include <QString>

class QTabBar;
class QWidget;

namespace qhosttykde {

// Konsole's Monitor for Activity and Monitor for Silence, per tab. The flags
// are properties on the tab's page, so they go wherever the page goes.
inline constexpr const char* monitorActivityProperty =
    "qhostty-kde-monitor-activity";
inline constexpr const char* monitorSilenceProperty =
    "qhostty-kde-monitor-silence";
// "activity", "silence", or empty when the tab has nothing to report. Set while
// the tab is in the background, and cleared when it is shown.
inline constexpr const char* tabAttentionProperty = "qhostty-kde-attention";

// How long a tab must be quiet before it counts as silent. Tests shorten it.
inline constexpr int defaultSilenceMs = 10000;
void setSilenceInterval(int ms);

// Shows the tab's state in the bar: the lock of Prevent Closing wins, then
// the marker for activity or silence.
void updateTabIcon(QTabBar* tabBar, int index, QWidget* page);

// Clears the marker of whichever tab becomes current.
void watchCurrentTab(QTabBar* tabBar);

// Turns monitoring on or off for a tab.
void setMonitorActivity(QTabBar* tabBar, int index, QWidget* page, bool on);
void setMonitorSilence(QTabBar* tabBar, int index, QWidget* page, bool on);

}  // namespace qhosttykde

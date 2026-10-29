#pragma once

#include <QPoint>
#include <QPointF>
#include <Qt>

// QMouseEvent positions use logical widget coordinates. The embedded Ghostty
// runtime applies the surface content scale, so the host must not scale again.
[[nodiscard]] QPointF ghosttySurfaceMousePosition(
    const QPointF& logicalPosition,
    qreal devicePixelRatio);

// How a wheel event goes to Ghostty: `precise` deltas are pixels, as from a
// touchpad, and the others are wheel notches, which Ghostty scrolls by its
// discrete multiplier. A mouse wheel notch is 120 with no scroll phase; some
// platforms report a pixel delta for it too, which must not make it precise.
struct GhosttyWheelScroll {
  QPointF delta;
  bool precise = false;
};

[[nodiscard]] GhosttyWheelScroll ghosttyWheelScroll(const QPoint& pixelDelta,
                                                    const QPoint& angleDelta,
                                                    Qt::ScrollPhase phase);

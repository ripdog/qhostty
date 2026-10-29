#include "InputCoordinates.h"

QPointF ghosttySurfaceMousePosition(const QPointF& logicalPosition,
                                    qreal devicePixelRatio) {
  Q_ASSERT(devicePixelRatio > 0);
  Q_UNUSED(devicePixelRatio);
  return logicalPosition;
}

GhosttyWheelScroll ghosttyWheelScroll(const QPoint& pixelDelta,
                                      const QPoint& angleDelta,
                                      Qt::ScrollPhase phase) {
  const bool notch = phase == Qt::NoScrollPhase && !angleDelta.isNull() &&
                     angleDelta.x() % 120 == 0 && angleDelta.y() % 120 == 0;
  const bool precise = !pixelDelta.isNull() && !notch;
  return {precise ? QPointF(pixelDelta) : QPointF(angleDelta) / 120.0,
          precise};
}

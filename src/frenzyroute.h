#pragma once
#include <QRect>

class QRandomGenerator;

class FrenzyRoute {
  public:
    explicit FrenzyRoute(QRect bounds = {}) : m_bounds(bounds) {}
    QPoint targetFor(QPointF position, qint64 elapsedMs, QRandomGenerator &random);

  private:
    QRect m_bounds; // Allowed positions of the pet window's top-left corner.
    QPoint m_target;
    qint64 m_nextTurnMs = 0;
};

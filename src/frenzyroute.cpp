#include "frenzyroute.h"
#include <QRandomGenerator>

QPoint FrenzyRoute::targetFor(QPointF position, qint64 elapsedMs, QRandomGenerator &random) {
    if (m_bounds.size() == QSize(1, 1))
        return m_bounds.topLeft();
    if (elapsedMs < m_nextTurnMs && position != QPointF(m_target))
        return m_target;

    // Aiming at an actual edge keeps each leg straight until its deadline or contact.
    const auto edge = [&](qreal from, int low, int high) {
        if (from <= low)
            return high;
        if (from >= high)
            return low;
        return random.bounded(2) ? high : low;
    };
    const auto interior = [&](int low, int high) {
        return high - low > 1 ? random.bounded(low + 1, high) : low;
    };
    const int left = m_bounds.left(), right = m_bounds.right();
    const int top = m_bounds.top(), bottom = m_bounds.bottom();
    const QPoint previous = m_target;
    if (top == bottom || (left != right && random.bounded(2)))
        m_target = {edge(position.x(), left, right), interior(top, bottom)};
    else
        m_target = {interior(left, right), edge(position.y(), top, bottom)};
    if (m_nextTurnMs && m_target == previous)
        m_target = {left + (right - previous.x()), top + (bottom - previous.y())};
    m_nextTurnMs = elapsedMs + random.bounded(1000, 2001);
    return m_target;
}

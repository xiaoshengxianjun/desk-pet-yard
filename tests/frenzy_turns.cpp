#include "frenzyroute.h"
#include <QDebug>
#include <QLineF>
#include <QRandomGenerator>

int testFrenzyTurns() {
    // Start near the corner of a secondary screen and replay reproducible headings without waiting.
    constexpr int tickMs = 20;
    constexpr double step = 196.0 * tickMs / 1000;
    int timedTurns = 0, earlyBounces = 0;
    for (unsigned seed = 0; seed < 64; ++seed) {
        const QRect bounds(-1490, 44, seed % 3 == 1 ? 1 : 1450, seed % 3 == 2 ? 1 : 870);
        QRandomGenerator random(seed);
        FrenzyRoute route(bounds);
        QPointF position = bounds.bottomRight() - QPoint(bounds.width() > 1 ? 3 : 0, bounds.height() > 1 ? 4 : 0);
        QPoint target = route.targetFor(position, 0, random);
        int lastTurn = 0;
        for (int now = tickMs; now < 10000; now += tickMs) {
            const double distance = QLineF(position, target).length();
            const bool arrived = distance <= step;
            position = arrived ? QPointF(target) : position + (QPointF(target) - position) * (step / distance);
            const QPoint next = route.targetFor(position, now, random);
            if (next == target && !arrived) {
                if (now - lastTurn >= 2000) {
                    qWarning() << "No turn within two seconds" << seed << now;
                    return 1;
                }
                continue;
            }
            const int interval = now - lastTurn;
            if (arrived) {
                const bool atWall = bounds.contains(target) && !bounds.adjusted(1, 1, -1, -1).contains(target);
                if (!atWall || next == target || !bounds.contains(next)) {
                    qWarning() << "Invalid edge turn" << target << next;
                    return 1;
                }
                earlyBounces += interval < 1000;
            } else {
                if (interval < 1000) {
                    qWarning() << "Turn before one second inside screen" << seed << now << interval;
                    return 1;
                }
                ++timedTurns;
            }
            target = next;
            lastTurn = now;
        }
    }
    qInfo() << "Scheduled turns:" << timedTurns << "edge turns under one second:" << earlyBounces;
    return timedTurns && earlyBounces ? 0 : 1;
}

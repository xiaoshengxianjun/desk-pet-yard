#include "yard.h"
#include <QApplication>
#include <QEventLoop>
#include <QScreen>

int testEdgeRun(Yard &yard, bool startOnLeft) {
    auto &pet = yard.pet();
    const QRect area = pet.screen()->availableGeometry();
    const int left = area.left(), right = area.right() + 1 - pet.width();
    if (startOnLeft)
        pet.restoreHome({{"screen", pet.screen()->name()}, {"dx", right - left - 18}, {"dy", 28}});
    const auto home = pet.home();
    // Start a little away from the saved home to distinguish the two return destinations.
    pet.setPosition(pet.position() + QPoint(startOnLeft ? 8 : -8, -5));
    const QPoint start = pet.position();
    const int edge = startOnLeft ? right : left;
    const int direction = startOnLeft ? 1 : -1;
    const double expectedMs = 2.0 * qAbs(edge - start.x()) / 0.098;

    pet.menuRequested(area.center());
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    QAction *run = nullptr;
    if (menu) {
        for (auto *action : menu->actions())
            if (action->objectName() == "run")
                run = action;
        menu->close();
    }
    if (!run || run->text() != QStringLiteral("跑一跑")) {
        qWarning("Missing horizontal run command");
        return 1;
    }
    QEventLoop loop;
    bool reachedEdge = false, correctPath = true;
    int previous = start.x();
    QObject::connect(&pet, &PetWindow::frameChanged, &loop, [&] {
        const int x = pet.x();
        const int forward = (x - previous) * direction;
        correctPath &= reachedEdge ? forward <= 0 : forward >= 0;
        correctPath &= pet.y() == start.y() && x >= left && x <= right;
        reachedEdge |= x == edge;
        previous = x;
        if (pet.action() == "idle")
            loop.quit();
    });
    QElapsedTimer clock;
    clock.start();
    run->trigger();
    if (pet.action() != "run")
        return 1;
    QTimer::singleShot(qRound(expectedMs * 1.3) + 2000, &loop, &QEventLoop::quit);
    loop.exec();
    if (!reachedEdge || !correctPath || pet.action() != "idle" || pet.position() != start ||
        pet.home() != home || qAbs(clock.elapsed() - expectedMs) > expectedMs * 0.12 + 250) {
        qWarning() << "Horizontal run" << start << edge << reachedEdge << correctPath << pet.position()
                   << pet.action() << "elapsed/expected ms" << clock.elapsed() << expectedMs;
        return 1;
    }
    pet.setPosition(QPoint(edge, start.y()));
    run->trigger();
    pet.play("walk");
    QEventLoop firstSteps;
    QTimer::singleShot(180, &firstSteps, &QEventLoop::quit);
    firstSteps.exec();
    if (qAbs(pet.x() - edge) > 20) {
        qWarning() << "Walk jumped after interrupting a run" << edge << pet.x();
        return 1;
    }
    return 0;
}

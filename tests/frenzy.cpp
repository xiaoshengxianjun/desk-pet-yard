#include "yard.h"
#include <QApplication>
#include <QEventLoop>
#include <QKeyEvent>
#include <QMouseEvent>
#include <QScreen>
#include <QSet>
#include <QLineF>

namespace {
void waitFor(int ms) {
    QEventLoop loop;
    QTimer::singleShot(ms, &loop, &QEventLoop::quit);
    loop.exec();
}

void pressKey(QMenu &menu, Qt::Key key) {
    QKeyEvent event(QEvent::KeyPress, key, Qt::NoModifier);
    QApplication::sendEvent(&menu, &event);
}

void mouse(PetWindow &pet, QEvent::Type type, QPoint global, Qt::MouseButton button, Qt::MouseButtons down) {
    QMouseEvent event(type, pet.mapFromGlobal(global), global, button, down, Qt::NoModifier);
    QApplication::sendEvent(&pet, &event);
}
}

int testFrenzy(Yard &yard, Store &store, bool dragHome) {
    int result = 0;
    const auto expect = [&](bool ok, const char *message) {
        if (!ok) {
            qWarning() << "FAIL:" << message;
            result = 1;
        }
    };
    auto &pet = yard.pet();
    waitFor(150);
    const QRect area = pet.screen()->availableGeometry();
    if (dragHome) {
        const QPoint local = pet.mask().boundingRect().center();
        const QPoint leftHome(area.left() + 18, pet.y());
        mouse(pet, QEvent::MouseButtonPress, pet.position() + local, Qt::LeftButton, Qt::LeftButton);
        mouse(pet, QEvent::MouseMove, leftHome + local, Qt::NoButton, Qt::LeftButton);
        mouse(pet, QEvent::MouseButtonRelease, leftHome + local, Qt::LeftButton, Qt::NoButton);
        expect(pet.position() == leftHome && store.read("pet")["home"].toObject() == pet.home(),
               "dragging to the bottom left saves that home");
    }
    const QPoint origin = pet.position();
    const auto home = pet.home();
    if (dragHome) {
        pet.play("run");
        waitFor(130);
        expect(pet.position() != origin, "start roaming away from the saved home");
    }
    pet.menuRequested(area.center());
    waitFor(100);
    auto *menu = qobject_cast<QMenu *>(QApplication::activePopupWidget());
    if (!menu || menu->objectName() != "petMenu") {
        qWarning("Pet popup did not open");
        return 1;
    }
    QAction *run = nullptr, *frenzy = nullptr, *calf = nullptr, *quiet = nullptr;
    for (auto *action : menu->actions()) {
        if (action->objectName() == "run")
            run = action;
        if (action->objectName() == "frenzy")
            frenzy = action;
        if (action->objectName() == "quiet")
            quiet = action;
        if (auto *submenu = action->menu())
            for (auto *choice : submenu->actions())
                if (choice->objectName() == "pet-calf")
                    calf = choice;
    }
    if (!run || !frenzy || !calf || !quiet) {
        qWarning("Missing pet commands");
        return 1;
    }
    expect(frenzy->text() == QStringLiteral("发疯（10 秒）"), "menu shows ten seconds");
    auto *header = menu->findChild<QWidget *>("petHeader");
    auto *portrait = menu->findChild<QLabel *>("portrait");
    auto *name = menu->findChild<QLabel *>("petName");
    auto *detail = menu->findChild<QLabel *>("petDetail");
    expect(header && portrait && name && detail && header->rect().contains(portrait->geometry()) &&
           name->height() >= name->sizeHint().height() && detail->height() >= detail->sizeHint().height(),
           "header shows the whole portrait and both text lines");
    menu->setActiveAction(run);
    pressKey(*menu, Qt::Key_Down);
    expect(menu->activeAction() == frenzy, "keyboard can select frenzy");
    const QString capture = qEnvironmentVariable("DESKPET_MENU_CAPTURE");
    if (!capture.isEmpty())
        expect(menu->grab().save(capture), "saved menu preview");
    QElapsedTimer clock;
    clock.start();
    pressKey(*menu, Qt::Key_Return);
    expect(!menu->isVisible() && pet.action() == "frenzy", "popup starts motion and dismisses");

    bool stayedOnScreen = true, paced = true;
    QPoint previous = pet.position();
    qint64 lastSample = clock.elapsed();
    double pathLength = 0;
    QRect traveled(previous, QSize(1, 1));
    QSet<int> frames;
    while (pet.action() == "frenzy" && clock.elapsed() < 11500) {
        frames.insert(pet.tile());
        waitFor(46);
        const auto now = clock.elapsed();
        const double distance = QLineF(previous, pet.position()).length();
        // Sampling can fall either side of a timer tick.
        paced &= distance <= 0.196 * (now - lastSample) + 9;
        pathLength += distance;
        previous = pet.position();
        lastSample = now;
        traveled |= QRect(previous, QSize(1, 1));
        stayedOnScreen &= area.contains(pet.geometry());
    }
    expect(clock.elapsed() >= 9950 && clock.elapsed() < 10800, "ten-second deadline");
    expect(paced && pathLength > 1650 && pathLength < 2050, "frenzy moves at double ordinary run speed");
    expect(stayedOnScreen && traveled.width() > 30 && traveled.height() > 20,
           "moves on both axes inside the available screen");
    expect(frames.size() >= 4 && pet.action() == "returnHome", "running switches to a separate walk home");

    const double walkDistance = QLineF(pet.position(), origin).length();
    const auto walkStart = clock.elapsed();
    const double walkDeadline = walkStart + walkDistance / .043 + 3000;
    bool walking = true;
    while (pet.action() == "returnHome" && clock.elapsed() < walkDeadline) {
        walking &= pet.tile() >= 8 && pet.tile() < 20;
        waitFor(62);
        const auto now = clock.elapsed();
        const auto current = pet.position();
        walking &= QLineF(previous, current).length() <= 0.043 * (now - lastSample) + 6;
        walking &= QLineF(current, origin).length() <= QLineF(previous, origin).length() + 1;
        walking &= area.contains(pet.geometry()) && pet.home() == home;
        previous = current;
        lastSample = now;
    }
    expect(walking && clock.elapsed() - walkStart >= walkDistance / .043 - 160,
           "takes walking steps from the endpoint towards the saved home");
    expect(pet.action() == "idle", "arrival stops the walk");
    if (pet.position() != origin)
        qWarning() << "Initial and final position" << origin << pet.position() << area << pet.home();
    expect(pet.home() == home && pet.position() == origin, "returns to original saved home");
    int idleUpdates = 0;
    const auto observation = QObject::connect(&pet, &PetWindow::frameChanged, [&] { ++idleUpdates; });
    waitFor(180);
    QObject::disconnect(observation);
    expect(idleUpdates == 0, "motion timer stops");
    if (dragHome)
        return result;

    calf->trigger();
    pet.menuRequested(area.center());
    expect(calf->isChecked() && detail && detail->text().contains(QStringLiteral("花斑小牛")),
           "popup reflects selected calf");
    pressKey(*menu, Qt::Key_Escape);
    frenzy->trigger();
    waitFor(200);
    expect(pet.action() == "frenzy" && pet.position() != origin, "calf also runs");
    yard.setSuspended(true);
    expect(!pet.isVisible() && pet.action() == "idle", "suspending cancels motion");
    yard.setSuspended(false);
    expect(pet.position() == origin && pet.home() == home, "wake restores home");

    frenzy->trigger();
    waitFor(180);
    const QPoint pickup = pet.position() + pet.mask().boundingRect().center();
    mouse(pet, QEvent::MouseButtonPress, pickup, Qt::LeftButton, Qt::LeftButton);
    expect(pet.action() == "idle", "holding the pet immediately interrupts frenzy");
    mouse(pet, QEvent::MouseMove, area.center(), Qt::NoButton, Qt::LeftButton);
    mouse(pet, QEvent::MouseButtonRelease, area.center(), Qt::LeftButton, Qt::NoButton);
    const auto moved = pet.position();
    expect(moved != origin && pet.home() != home && store.read("pet")["home"].toObject() == pet.home(),
           "dragging during frenzy saves the new home");
    quiet->trigger();
    frenzy->trigger();
    waitFor(180);
    store.write("reminder", {{"text", "check"}, {"next", 1}});
    yard.checkReminder();
    expect(yard.due() && pet.action() == "alert" && pet.position() == moved,
           "scheduled reminder interrupts frenzy at the new home");
    return result;
}

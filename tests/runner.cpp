#include "application.h"
#include "yard.h"
#include "reminders.h"
#include <QLineEdit>

#include <QApplication>
#include <QDateTimeEdit>
#include <QDialogButtonBox>
#include <QImage>
#include <QQuickItem>

#include <QTemporaryDir>
#include <QTimer>

int testAdoption();
int testReminderBubble(QApplication &app);
int testManagement(Yard &yard, Store &store);
int testNeighborhood(QApplication &app);
int testLifecycle(QApplication &app);
int testFrenzy(Yard &yard, Store &store, bool dragHome);
int testFrenzyTurns();
int testEdgeRun(Yard &yard, bool startOnLeft);

namespace {
int testVisit(QApplication &app, const QString &species) {
    Visit host, guest;
    QTcpSocket cancelled;
    QString ticket;
    bool onHost = false, onGuest = false;
    auto check = [&] {
        if (onHost && onGuest)
            QTimer::singleShot(0, &app, [&] { guest.finish(); });
    };
    QObject::connect(&host, &Visit::arrived, &app, [&](bool out, const QString &skin) {
        onHost = !out && skin == species;
        check();
    });
    QObject::connect(&guest, &Visit::arrived, &app, [&](bool out, const QString &skin) {
        onGuest = out && skin == species;
        check();
    });
    QObject::connect(&host, &Visit::ended, &app, [&] { app.exit(onHost && onGuest ? 0 : 4); });
    QObject::connect(&guest, &Visit::failed, &app, [&](const QString &s) {
        qWarning() << s;
        app.exit(5);
    });
    QObject::connect(&cancelled, &QTcpSocket::readyRead, &app, [&] {
        cancelled.disconnectFromHost();
    });
    QObject::connect(&cancelled, &QTcpSocket::disconnected, &app, [&] {
        QTimer::singleShot(0, &app, [&] {
            if (!guest.travel(ticket, species))
                app.exit(6);
        });
    });
    QTimer::singleShot(0, &app, [&] {
        ticket = host.invite(QHostAddress::LocalHost);
        if (ticket.isEmpty()) {
            app.exit(6);
            return;
        }
        cancelled.connectToHost(QHostAddress::LocalHost, quint16(QUrl(ticket).port()));
    });
    QTimer::singleShot(9000, &app, [&] { app.exit(7); });
    return app.exec();
}

int testPrototype(QApplication &app, Yard &yard, Store &store) {
    int result = 0;
    auto expect = [&](bool ok, const char *test) {
        if (!ok) {
            qWarning() << "FAIL:" << test;
            result = 1;
        }
    };
    QTimer::singleShot(200, &app, [&] {
        auto &pony = yard.pet();
        expect(pony.valid() && pony.isVisible(), "QML window");
        {
            PetWindow guest("calf", defaultPetScale, true);
            guest.showPet();
            PetMenu menu(guest);
            guest.menuRequested(guest.position());
            auto *detail = menu.findChild<QLabel *>("petDetail");
            expect(menu.isVisible() && detail && detail->text().contains(QStringLiteral("小牛")),
                   "visitor popup shows the guest");
            const auto commands = menu.actions();
            if (commands.size() == 2 && commands[1]->text() == QStringLiteral("投喂")) {
                commands[1]->trigger();
                expect(guest.action() == "eat" && pony.action() != "eat",
                       "visitor feed acts on guest only");
            } else {
                expect(false, "visitor feed only");
            }
        }
        const auto raster = pony.grabWindow().convertToFormat(QImage::Format_ARGB32);
        int coatPixels = 0, transparent = 0;
        for (int y = 0; y < raster.height(); ++y)
            for (int x = 0; x < raster.width(); ++x) {
                const QRgb pixel = raster.pixel(x, y);
                coatPixels += qAlpha(pixel) > 128 && qRed(pixel) > qGreen(pixel) + 16 &&
                              qGreen(pixel) > qBlue(pixel) + 6;
                transparent += qAlpha(pixel) == 0;
            }
        // The offscreen software QPA composites onto an opaque backing store.
        // Cocoa/Windows native captures additionally exercise window alpha.
        const bool native = QGuiApplication::platformName() != "offscreen";
        if (coatPixels <= 500 || (native && transparent <= 500)) {
            qWarning() << "Rendered image" << raster.size() << "coat pixels" << coatPixels
                       << "transparent pixels" << transparent << "root size" << pony.rootObject()->size();
        }
        if (qEnvironmentVariableIsSet("DESKPET_SMOKE_CAPTURE"))
            raster.save(qEnvironmentVariable("DESKPET_SMOKE_CAPTURE"));
        expect(coatPixels > 500, "visible chestnut texture");
        if (native)
            expect(transparent > 500, "native transparent margin");
        expect(!pony.mask().isEmpty() && !pony.mask().contains(QPoint(0, 0)), "silhouette hit region");
        expect(pony.size() == QSize(135, 120), "smaller default");
        auto trigger = [&](const QString &key) {
            for (auto *widget : QApplication::topLevelWidgets()) {
                if (auto *action = widget->findChild<QAction *>(key)) {
                    action->trigger();
                    return;
                }
            }
            expect(false, "menu action found");
        };
        const auto originMask = pony.mask();
        const QPoint corner = pony.position() + QPoint(pony.width(), pony.height());
        for (const QString species : {QStringLiteral("dog"), QStringLiteral("cat")}) {
            trigger("pet-" + species);
            const auto &type = petType(species);
            expect(pony.species() == species && !pony.mask().isEmpty() &&
                       !QImage(type.assetBase() + "-portrait.png").isNull(), "companion assets and selection");
            expect(store.read("pet")["coat"] == type.coat, "companion coat persisted");
            for (const QString action : {"walk", "run", "eat", "alert"}) {
                pony.play(action);
                expect(pony.action() == action, "companion animation available");
            }
            Yard restored(store, true);
            expect(restored.pet().valid() && restored.pet().species() == species, "companion restored");
        }
        trigger("pet-calf");
        expect(pony.species() == "calf" && originMask != pony.mask(), "distinct calf silhouette");
        auto *image = pony.rootObject()->findChild<QObject *>("coatAtlas");
        expect(image && image->property("source").toUrl() == pony.atlasSource(), "calf texture selected");
        const auto calfFrame = pony.grabWindow().convertToFormat(QImage::Format_ARGB32);
        int ivory = 0;
        const int w = calfFrame.width(), h = calfFrame.height();
        for (int y = 0; y < h; ++y)
            for (int x = 0; x < w; ++x) {
                if (!pony.mask().contains(QPoint(x * pony.width() / w, y * pony.height() / h)))
                    continue;
                const auto pixel = calfFrame.pixel(x, y);
                ivory += qAlpha(pixel) > 160 && qRed(pixel) > 180 && qGreen(pixel) > 170 &&
                         qBlue(pixel) > 145 && qRed(pixel) - qBlue(pixel) < 65;
            }
        expect(ivory > 250, "piebald calf rendered inside its input mask");
        for (int percent : petScales) {
            trigger("scale-" + QString::number(percent));
            expect(pony.size() == QSize(180,160) * (percent / 100.0), "actual window size");
            expect(pony.position() + QPoint(pony.width(), pony.height()) == corner, "bottom-right anchor");
            const auto mask = pony.mask();
            expect(!mask.isEmpty() && !mask.contains(QPoint(0,0)) &&
                       QRect(QPoint(0,0), pony.size()).contains(mask.boundingRect()),
                   "scaled clickable silhouette");
            expect(store.read("pet")["scalePercent"] == percent, "menu saves scale");
        }
        {
            Yard restored(store, true);
            expect(restored.pet().species() == "calf" && restored.pet().scalePercent() == 125,
                   "restored species and size");
        }
        trigger("scale-60");
        for (const auto &action : {"walk", "run", "alert"}) {
            pony.play(action);
            expect(pony.action() == action, "motion clip");
        }
        yard.feed();
        expect(pony.action() == "eat" && store.read("pet")["meal"].toInteger() > 0, "feed and persist");
        QTimer::singleShot(0, &app, [&] {
            auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
            auto *when = dialog ? dialog->findChild<QDateTimeEdit *>() : nullptr;
            auto *buttons = dialog ? dialog->findChild<QDialogButtonBox *>() : nullptr;
            if (!when || !buttons)
                qFatal("Missing reminder editor");
            auto future = QDateTime::currentDateTime().addDays(1);
            future.setTime(QTime(10, 0, 57));
            when->setDateTime(future);
            dialog->findChild<QLineEdit *>()->setText("Meeting");
            for (auto *button : buttons->buttons()) {
                if (buttons->buttonRole(button) == QDialogButtonBox::AcceptRole) {
                    button->click();
                    return;
                }
            }
            dialog->reject();
        });
        trigger("editReminder");
        const auto savedTime = QDateTime::fromSecsSinceEpoch(Reminders::list(store).value(0)["next"].toInteger());
        expect(savedTime.time() == QTime(10, 0), "first reminder matches the displayed minute");
        store.write("reminder", {{"text", "check"}, {"next", QDateTime::currentSecsSinceEpoch() - 1}});
        yard.checkReminder();
        expect(yard.due(), "missed reminder restored");
        yard.completeReminder();
        expect(store.read("reminder").isEmpty(), "completion");
        pony.play("walk");
        const int first = pony.tile();
        QTimer::singleShot(220, &app, [&, first] {
            expect(yard.pet().tile() != first, "walking advances");
            yard.setSuspended(true);
            expect(!yard.pet().isVisible(), "sleep");
            yard.setSuspended(true, Yard::PauseSource::Session);
            yard.setSuspended(false);
            expect(!yard.pet().isVisible(), "waking while locked keeps the pet suspended");
            yard.setSuspended(false, Yard::PauseSource::Session);
            expect(yard.pet().isVisible(), "wake and unlock");
            app.exit(result);
        });
    });
    return app.exec();
}
} // namespace

int main(int argc, char **argv) {
    // Developer tests default to an invisible platform, including when run outside CTest.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "offscreen");
    if (qgetenv("QT_QPA_PLATFORM") == "offscreen" && qEnvironmentVariableIsEmpty("QT_QUICK_BACKEND"))
        qputenv("QT_QUICK_BACKEND", "software");
#ifdef Q_OS_MACOS
    qputenv("QT_MAC_DISABLE_FOREGROUND_APPLICATION_TRANSFORM", "1");
#endif
    QApplication app(argc, argv);
    configureYardApp(app);
    const auto args = app.arguments();
    if (args.contains("--smoke-frenzy-turns"))
        return testFrenzyTurns();
    if (args.contains("--smoke-neighborhood"))
        return testNeighborhood(app);
    if (args.contains("--smoke-bubble"))
        return testReminderBubble(app);
    if (args.contains("--smoke-lan"))
        return testVisit(app, "calf");
    if (args.contains("--smoke-lan-dog"))
        return testVisit(app, "dog");
    if (args.contains("--smoke-lan-cat"))
        return testVisit(app, "cat");
    if (args.contains("--smoke-adoption"))
        return testAdoption();
    if (args.contains("--smoke-lifecycle"))
        return testLifecycle(app);
    if (args.size() == 3 && args[1] == "--open-yard") {
        // A duplicate should return before the event loop. Bound a regressed child
        // even when the runner is launched directly, outside CTest.
        bool timedOut = false;
        QTimer::singleShot(2500, &app, [&] {
            timedOut = true;
            if (auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget()))
                dialog->reject();
            app.exit(9);
        });
        const int result = runYard(app, args[2]);
        return timedOut ? 9 : result;
    }
    const bool sampleIdle = args.contains("--smoke-idle");
    const bool dragHome = args.contains("--smoke-frenzy-left");
    const bool frenzy = args.contains("--smoke-frenzy") || dragHome;
    const bool leftEdgeRun = args.contains("--smoke-edge-run-left");
    const bool edgeRun = leftEdgeRun || args.contains("--smoke-edge-run");
    if (!sampleIdle && !frenzy && !edgeRun && !args.contains("--smoke-test") && !args.contains("--smoke-management"))
        return 64;
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    Store store(temp.path());
    const auto &type = petType(dragHome || leftEdgeRun ? "calf" : "pony");
    if (!store.ready() || !store.write("pet", {{"species", type.species}, {"coat", type.coat}, {"name", QStringLiteral("栗子")},
                                             {"quiet", sampleIdle || frenzy || edgeRun}, {"introduced", true}}))
        return 3;
    Yard yard(store, true);
    if (!yard.ready())
        return 4;
    if (args.contains("--smoke-management"))
        return testManagement(yard, store);
    if (frenzy)
        return testFrenzy(yard, store, dragHome);
    if (edgeRun)
        return testEdgeRun(yard, leftEdgeRun);
    if (sampleIdle) {
        int frames = 0;
        QObject::connect(&yard.pet(), &PetWindow::frameChanged, &app, [&] { ++frames; });
        const int seconds = qBound(2, qEnvironmentVariableIntValue("DESKPET_IDLE_SECONDS"), 120);
        QTimer::singleShot(seconds * 1000, &app, &QCoreApplication::quit);
        app.exec();
        qInfo() << "Idle animation frame updates:" << frames;
        return frames ? 5 : 0;
    }
    return testPrototype(app, yard, store);
}

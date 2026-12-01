#include "application.h"
#include "store.h"
#include "yard.h"
#include <QApplication>
#include <QDialog>
#include <QFile>
#include <QLockFile>
#include <QProcess>
#include <QTemporaryDir>
#include <vector>

namespace {
bool copiesExit(const QString &directory) {
    std::vector<std::unique_ptr<QProcess>> copies;
    for (int i = 0; i < 6; ++i) {
        auto child = std::make_unique<QProcess>();
        child->start(QCoreApplication::applicationFilePath(), {"--open-yard", directory});
        copies.push_back(std::move(child));
    }
    bool ok = true;
    for (auto &child : copies) {
        if (!child->waitForFinished(4000) || child->exitStatus() != QProcess::NormalExit ||
            child->exitCode() != 0) {
            child->kill();
            child->waitForFinished(2000);
            ok = false;
        }
    }
    return ok;
}
} // namespace

int testLifecycle(QApplication &app) {
    QTemporaryDir temp;
    if (!temp.isValid())
        return 1;
    const QString lockPath = temp.filePath("yard.lock");
    bool cancelled = false;
    QTimer::singleShot(0, &app, [&] {
        auto *dialog = qobject_cast<QDialog *>(QApplication::activeModalWidget());
        if (!dialog)
            qFatal("Expected adoption on first launch");
        cancelled = copiesExit(temp.path());
        dialog->close();
    });
    if (runYard(app, temp.path()) != 0 || !cancelled || QFile::exists(lockPath))
        return 2;
    {
        Store store(temp.path());
        if (!store.read("pet").isEmpty() ||
            !store.write("pet", {{"species","pony"},{"coat","mist"},{"name","Lifecycle"},
                                 {"quiet",true},{"introduced",true}}))
            return 3;
    }
    bool quitThroughMenu = false;
    QTimer::singleShot(300, &app, [&] {
        const bool duplicatesExited = copiesExit(temp.path());
        bool showsHome = false;
        for (auto *widget : QApplication::topLevelWidgets())
            showsHome |= widget->objectName() == "management" && widget->isVisible();
        for (auto *widget : QApplication::topLevelWidgets()) {
            if (auto *quit = widget->findChild<QAction *>("quitYard")) {
                quitThroughMenu = duplicatesExited && showsHome;
                quit->trigger();
                return;
            }
        }
        app.exit(5);
    });
    if (runYard(app, temp.path()) != 0 || !quitThroughMenu || QFile::exists(lockPath))
        return 4;
    QLockFile nextLaunch(lockPath);
    return nextLaunch.tryLock() ? 0 : 5;
}

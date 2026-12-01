#include "application.h"
#include "adoption.h"
#include "yard.h"
#include <QApplication>
#include <QDir>
#include <QLockFile>
#include <QMessageBox>

#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
std::unique_ptr<QObject> observeSession(Yard &yard);
#endif

void configureYardApp(QApplication &app) {
    QQuickWindow::setDefaultAlphaBuffer(true);
    app.setOrganizationName("DeskPetYard");
    app.setApplicationName("DeskPetYard");
    app.setApplicationDisplayName(QStringLiteral("桌角小宠"));
    app.setApplicationVersion(DESKPET_VERSION);
    app.setQuitOnLastWindowClosed(false);
    app.setWindowIcon(QIcon(":/assets/pony/icon.png"));
}

int runYard(QApplication &app, const QString &directory) {
    if (directory.isEmpty() || !QDir().mkpath(directory))
        return 1;
    QLockFile lock(QDir(directory).filePath("yard.lock"));
    lock.setStaleLockTime(0); // A live desktop pet may own this lock for days.
    if (!lock.tryLock()) {
        if (lock.error() == QLockFile::LockFailedError)
            return 0;
        qCritical() << "Cannot lock pet directory:" << directory << lock.error();
        return 2;
    }
    Store store(directory);
    if (!store.ready()) {
        QMessageBox::critical(nullptr, QStringLiteral("无法启动桌角小宠"), store.error());
        return 3;
    }
    bool newlyAdopted = false;
    if (!ensurePetAdopted(store, &newlyAdopted))
        return 0;
    Yard yard(store);
    if (!yard.ready())
        return 4;
    if (!newlyAdopted)
        yard.openManagement();
#if defined(Q_OS_MACOS) || defined(Q_OS_WIN)
    auto observer = observeSession(yard);
#endif
    return app.exec();
}

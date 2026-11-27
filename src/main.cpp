#include "application.h"
#include <QApplication>
#include <QStandardPaths>

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    configureYardApp(app);
    for (const auto &argument : app.arguments()) {
        if (argument.startsWith("--smoke-"))
            return 64; // Smoke tests live in the separate developer test executable.
    }
    return runYard(app, QStandardPaths::writableLocation(QStandardPaths::AppDataLocation));
}

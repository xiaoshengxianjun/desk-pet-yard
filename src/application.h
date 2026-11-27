#pragma once
#include <QString>

class QApplication;
void configureYardApp(QApplication &app);
int runYard(QApplication &app, const QString &directory);

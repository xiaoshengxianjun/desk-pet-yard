#pragma once
#include <QJsonObject>
#include <QList>

class Store;
class QWidget;

namespace Reminders {
QList<QJsonObject> list(const Store &store);
bool replace(Store &store, const QString &id, const QJsonObject &task);
int bubbleSeconds(const QJsonObject &task);
int intervalSeconds(int repeat);
QString repeatLabel(int repeat);
bool edit(QWidget *parent, Store &store, const QJsonObject &existing = {});
}

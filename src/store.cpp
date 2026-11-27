#include "store.h"
#include <QDir>
#include <QJsonDocument>
#include <QSqlError>
#include <QSqlQuery>
#include <QDebug>
#include <QUuid>

Store::Store(const QString &directory) {
    if (!QDir().mkpath(directory)) {
        m_error = QStringLiteral("无法创建数据目录 %1").arg(directory);
        return;
    }
    m_db = QSqlDatabase::addDatabase("QSQLITE", QUuid::createUuid().toString());
    m_db.setDatabaseName(QDir(directory).filePath("yard.sqlite3"));
    if (!m_db.open()) {
        m_error = m_db.lastError().text();
        return;
    }
    QSqlQuery query(m_db);
    if (!query.exec("CREATE TABLE IF NOT EXISTS state (name TEXT PRIMARY KEY, data TEXT NOT NULL)"))
        m_error = query.lastError().text();
}

Store::~Store() {
    if (!m_db.isValid())
        return;
    const QString name = m_db.connectionName();
    m_db.close();
    m_db = QSqlDatabase();
    QSqlDatabase::removeDatabase(name);
}

QJsonObject Store::read(const QString &key) const {
    QSqlQuery query(m_db);
    query.prepare("SELECT data FROM state WHERE name=?");
    query.addBindValue(key);
    if (query.exec() && query.next())
        return QJsonDocument::fromJson(query.value(0).toByteArray()).object();
    return {};
}

bool Store::write(const QString &key, const QJsonObject &value) {
    QSqlQuery query(m_db);
    query.prepare("INSERT OR REPLACE INTO state(name,data) VALUES(?,?)");
    query.addBindValue(key);
    query.addBindValue(QJsonDocument(value).toJson(QJsonDocument::Compact));
    if (query.exec())
        return true;
    qWarning() << "Save failed:" << key << query.lastError().text();
    return false;
}

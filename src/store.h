#pragma once
#include <QJsonObject>
#include <QSqlDatabase>
#include <QString>

class Store {
  public:
    explicit Store(const QString &directory);
    ~Store();
    bool ready() const { return m_error.isEmpty(); }
    QString error() const { return m_error; }
    QJsonObject read(const QString &key) const;
    bool write(const QString &key, const QJsonObject &value);

  private:
    QSqlDatabase m_db;
    QString m_error;
};

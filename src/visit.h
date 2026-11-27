#pragma once
#include <QObject>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

// One explicitly invited guest, with a short-lived shared secret and bounded lifetime.
class Visit final : public QObject {
    Q_OBJECT
  public:
    Visit();
    QString invite(const QHostAddress &address);
    bool travel(const QString &invitation, const QString &species);
    void finish();
    bool active() const { return m_arrived; }
    static QList<QHostAddress> addresses();
  signals:
    void arrived(bool outgoing, QString species);
    void ended();
    void failed(QString detail);

  private:
    void watch(QTcpSocket *socket, bool outgoing);
    void receive();
    void releasePeer();
    void fail(const QString &text);
    QByteArray proof(const QByteArray &role) const;
    QTcpServer m_server;
    QTcpSocket *m_socket = nullptr;
    QTimer m_ticketTimer, m_sessionTimer;
    QByteArray m_key, m_nonce, m_coat;
    bool m_outgoing = false, m_arrived = false, m_proofSent = false;
};

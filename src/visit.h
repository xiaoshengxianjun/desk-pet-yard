#pragma once
#include <QObject>
#include <QHostAddress>
#include <QTcpServer>
#include <QTcpSocket>
#include <QTimer>

// One authenticated visit, with a short-lived shared secret and bounded lifetime.
class Visit final : public QObject {
    Q_OBJECT
  public:
    Visit();
    QString invite(const QHostAddress &address, const QHostAddress &expectedPeer = {});
    bool travel(const QString &invitation, const QString &species);
    void finish();
    void setAllowed(bool allowed);
    bool busy() const { return m_socket || m_server.isListening(); }
    bool active() const { return m_arrived; }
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
    QHostAddress m_expectedPeer;
    bool m_allowed = true;
    bool m_outgoing = false, m_arrived = false, m_proofSent = false;
};

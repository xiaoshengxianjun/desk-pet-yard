#pragma once
#include <QElapsedTimer>
#include <QHostAddress>
#include <QObject>
#include <QTimer>
#include <QUdpSocket>

class Visit;

// Discover another running yard on the local link, then use its single-use TCP ticket.
class Neighborhood final : public QObject {
  public:
    explicit Neighborhood(Visit &visit, quint16 port = 45837);
    void setEnabled(bool enabled);
    void setSpecies(const QString &species) { m_species = species; }
    void knock(const QList<QHostAddress> &destinations, quint16 port);
    quint16 localPort() const { return m_udp.localPort(); }
  private:
    void tick();
    void receive();
    bool listen();
    Visit &m_visit;
    const quint16 m_port;
    QUdpSocket m_udp;
    QTimer m_schedule, m_drain;
    QElapsedTimer m_requestAge, m_lastVisit;
    QByteArray m_request;
    QString m_species;
    bool m_enabled = false;
};

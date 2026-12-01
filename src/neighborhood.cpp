#include "neighborhood.h"
#include "visit.h"
#include <QNetworkDatagram>
#include <QNetworkInterface>
#include <QRandomGenerator>
#include <QUuid>
#include <QUrl>

namespace {
constexpr int minute = 60000;
const QByteArray prefix = "DPY/1";
QHostAddress localInterfaceFor(const QHostAddress &sender) {
    if (sender.isLoopback())
        return QHostAddress::LocalHost;
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsRunning) || iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const auto &entry : iface.addressEntries()) {
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && entry.prefixLength() > 0 &&
                sender.isInSubnet(entry.ip(), entry.prefixLength()))
                return entry.ip();
        }
    }
    return {};
}
}

Neighborhood::Neighborhood(Visit &visit, quint16 port) : m_visit(visit), m_port(port) {
    m_visit.setAllowed(false);
    m_drain.setSingleShot(true);
    connect(&m_drain, &QTimer::timeout, this, &Neighborhood::receive);
    m_schedule.setSingleShot(true);
    m_schedule.setTimerType(Qt::VeryCoarseTimer);
    connect(&m_schedule, &QTimer::timeout, this, &Neighborhood::tick);
    connect(&m_udp, &QUdpSocket::readyRead, this, &Neighborhood::receive);
    connect(&m_visit, &Visit::arrived, this, [this] {
        m_request.clear();
        m_lastVisit.start();
    });
}

bool Neighborhood::listen() {
    return m_udp.state() == QAbstractSocket::BoundState ||
           m_udp.bind(QHostAddress::AnyIPv4, m_port, QUdpSocket::DontShareAddress);
}

void Neighborhood::setEnabled(bool enabled) {
    if (enabled == m_enabled)
        return;
    m_enabled = enabled;
    m_request.clear();
    m_visit.setAllowed(enabled);
    if (!enabled) {
        m_schedule.stop();
        m_drain.stop();
        m_udp.close();
        return;
    }
    listen();
    m_schedule.start(QRandomGenerator::global()->bounded(2 * minute, 5 * minute));
}

void Neighborhood::tick() {
    if (!m_enabled)
        return;
    if (listen()) {
        QList<QHostAddress> destinations;
        for (const auto &iface : QNetworkInterface::allInterfaces()) {
            const auto flags = iface.flags();
            if (!flags.testFlag(QNetworkInterface::IsRunning) || !flags.testFlag(QNetworkInterface::CanBroadcast))
                continue;
            for (const auto &entry : iface.addressEntries()) {
                const auto broadcast = entry.broadcast();
                if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !broadcast.isNull() &&
                    !destinations.contains(broadcast))
                    destinations.append(broadcast);
            }
        }
        knock(destinations, m_port);
    }
    m_schedule.start(QRandomGenerator::global()->bounded(12 * minute, 24 * minute));
}

void Neighborhood::knock(const QList<QHostAddress> &destinations, quint16 port) {
    if (!m_enabled || m_visit.busy() || (m_lastVisit.isValid() && m_lastVisit.elapsed() < 12 * minute))
        return;
    m_request = QUuid::createUuid().toRfc4122().toHex();
    m_requestAge.start();
    for (const auto &dest : destinations)
        m_udp.writeDatagram(prefix + " K " + m_request, dest, port);
}

void Neighborhood::receive() {
    // Yield to window and timer events even on a busy broadcast domain.
    for (int count = 0; count < 32 && m_enabled && m_udp.hasPendingDatagrams(); ++count) {
        auto packet = m_udp.receiveDatagram(256);
        if (!packet.isValid() || m_visit.busy() || (m_lastVisit.isValid() && m_lastVisit.elapsed() < 12 * minute))
            continue;
        const auto words = packet.data().split(' ');
        if (words.size() < 3 || words[0] != prefix || words[2].size() != 32)
            continue;
        auto sender = packet.senderAddress();
        auto local = localInterfaceFor(sender);
        if (local.isNull())
            continue;
        if (words.size() == 3 && words[1] == "K") {
            if (words[2] == m_request || QByteArray::fromHex(words[2]).toHex() != words[2])
                continue;
            // When simultaneous requests cross, only the lower nonce makes the offer.
            if (!m_request.isEmpty() && m_requestAge.elapsed() < 7000 && m_request > words[2])
                continue;
            auto ticket = m_visit.invite(local, sender);
            if (!ticket.isEmpty()) {
                m_request.clear();
                m_udp.writeDatagram(prefix + " O " + words[2] + ' ' + ticket.toLatin1(), sender, packet.senderPort());
            }
        } else if (words.size() == 4 && words[1] == "O" && words[2] == m_request && m_requestAge.elapsed() < 7000) {
            const auto ticket = QString::fromLatin1(words[3]);
            if (QHostAddress(QUrl(ticket).host()) == sender) {
                m_request.clear();
                m_visit.travel(ticket, m_species);
            }
        }
    }
    if (m_enabled && m_udp.hasPendingDatagrams())
        m_drain.start(0);
}

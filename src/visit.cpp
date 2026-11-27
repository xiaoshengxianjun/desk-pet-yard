#include "visit.h"
#include "pettype.h"
#include <QMessageAuthenticationCode>
#include <QNetworkInterface>
#include <QRegularExpression>
#include <QUuid>
#include <QUrl>

namespace {
QByteArray randomToken() { return QUuid::createUuid().toRfc4122().toHex(); }
bool onLocalLink(const QHostAddress &address) {
    if (address.isLoopback())
        return true;
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsRunning))
            continue;
        for (const auto &entry : iface.addressEntries())
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && entry.prefixLength() > 0 &&
                address.isInSubnet(entry.ip(), entry.prefixLength()))
                return true;
    }
    return false;
}
} // namespace

Visit::Visit() {
    m_ticketTimer.setSingleShot(true);
    m_sessionTimer.setSingleShot(true);
    connect(&m_ticketTimer, &QTimer::timeout, this, &Visit::finish);
    connect(&m_sessionTimer, &QTimer::timeout, this, [this] {
        if (m_arrived)
            finish();
        else
            fail(QStringLiteral("连接超时。请确认两台电脑在允许互访的局域网中。"));
    });
    connect(&m_server, &QTcpServer::newConnection, this, [this] {
        while (m_server.hasPendingConnections()) {
            auto *peer = m_server.nextPendingConnection();
            if (m_socket || !onLocalLink(peer->peerAddress())) {
                peer->abort();
                peer->deleteLater();
                continue;
            }
            watch(peer, false);
            m_nonce = randomToken();
            peer->write("YARD1 " + m_nonce + '\n');
        }
    });
}

QList<QHostAddress> Visit::addresses() {
    QList<QHostAddress> result;
    for (const auto &iface : QNetworkInterface::allInterfaces()) {
        if (!iface.flags().testFlag(QNetworkInterface::IsRunning) ||
            iface.flags().testFlag(QNetworkInterface::IsLoopBack))
            continue;
        for (const auto &entry : iface.addressEntries())
            if (entry.ip().protocol() == QAbstractSocket::IPv4Protocol && !result.contains(entry.ip()))
                result.append(entry.ip());
    }
    return result;
}

QString Visit::invite(const QHostAddress &address) {
    finish();
    if (!m_server.listen(address, 0)) {
        emit failed(m_server.errorString());
        return {};
    }
    m_key = randomToken();
    m_ticketTimer.start(120000);
    return QStringLiteral("yard://%1:%2/%3")
        .arg(address.toString())
        .arg(m_server.serverPort())
        .arg(QString::fromLatin1(m_key));
}

bool Visit::travel(const QString &invitation, const QString &species) {
    const QUrl url(invitation.trimmed(), QUrl::StrictMode);
    const QHostAddress target(url.host());
    const QByteArray key = url.path().mid(1).toLatin1();
    static const QRegularExpression token("^[0-9a-f]{32}$");
    if (!url.isValid() || url.scheme() != "yard" || !url.userInfo().isEmpty() || url.hasQuery() ||
        url.hasFragment() || url.port() < 1 || url.port() > 65535 ||
        target.protocol() != QAbstractSocket::IPv4Protocol || !onLocalLink(target) ||
        !token.match(QString::fromLatin1(key)).hasMatch()) {
        emit failed(QStringLiteral("邀请格式有误，或地址不在本机局域网。"));
        return false;
    }
    finish();
    m_key = key;
    m_coat = petType(species).coat.toLatin1();
    auto *socket = new QTcpSocket(this);
    watch(socket, true);
    socket->connectToHost(target, quint16(url.port()));
    return true;
}

void Visit::watch(QTcpSocket *socket, bool outgoing) {
    m_socket = socket;
    m_outgoing = outgoing;
    m_proofSent = false;
    socket->setReadBufferSize(512);
    connect(socket, &QTcpSocket::readyRead, this, &Visit::receive);
    connect(socket, &QTcpSocket::disconnected, this, [this] {
        if (m_arrived)
            finish();
        else
            fail(QStringLiteral("串门连接已断开，请确认双方的邀请和宠物版本。"));
    });
    connect(socket, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError err) {
        if (err != QAbstractSocket::RemoteHostClosedError && m_socket)
            fail(m_socket->errorString());
    });
    m_sessionTimer.start(6000);
}

QByteArray Visit::proof(const QByteArray &role) const {
    return QMessageAuthenticationCode::hash("yard-1|" + role + '|' + m_nonce + '|' + m_coat, m_key,
                                            QCryptographicHash::Sha256)
        .toHex();
}

void Visit::receive() {
    if (!m_socket)
        return;
    if (m_arrived) {
        finish();
        return;
    }
    if (m_socket->bytesAvailable() > 180) {
        fail(QStringLiteral("串门消息格式无效。"));
        return;
    }
    if (!m_socket->canReadLine())
        return;
    const auto words = m_socket->readLine(180).trimmed().split(' ');
    static const QRegularExpression nonce("^[0-9a-f]{32}$");
    if (m_outgoing && !m_proofSent && words.size() == 2 && words[0] == "YARD1" &&
        nonce.match(QString::fromLatin1(words[1])).hasMatch()) {
        m_nonce = words[1];
        m_proofSent = true;
        m_socket->write("VISIT " + m_coat + ' ' + proof("guest") + '\n');
        return;
    }
    if (!m_outgoing && words.size() == 3 && words[0] == "VISIT" &&
        (words[1] == "chestnut" || words[1] == "piebald" || words[1] == "mist")) {
        m_coat = words[1];
        if (words[2] != proof("guest")) {
            fail(QStringLiteral("邀请验证失败。"));
            return;
        }
        m_socket->write("WELCOME " + proof("host") + '\n');
    } else if (!(m_outgoing && m_proofSent && words.size() == 2 && words[0] == "WELCOME" &&
                 words[1] == proof("host"))) {
        fail(QStringLiteral("邀请失效或协议版本不一致。"));
        return;
    }
    m_server.close();
    m_ticketTimer.stop();
    m_key.clear();
    m_arrived = true;
    m_sessionTimer.start(30000);
    // Older peers use "mist" for a pony; authenticate that original token before mapping it.
    emit arrived(m_outgoing, m_coat == "piebald" ? QStringLiteral("calf") : QStringLiteral("pony"));
}

void Visit::fail(const QString &text) {
    // A cancelled or incomplete incoming handshake does not consume the owner's invitation.
    if (!m_arrived && !m_outgoing && m_server.isListening()) {
        releasePeer();
        return;
    }
    finish();
    emit failed(text);
}
void Visit::finish() {
    const bool wasActive = m_arrived;
    m_arrived = false;
    m_server.close();
    m_ticketTimer.stop();
    releasePeer();
    m_key.clear();
    if (wasActive)
        emit ended();
}

void Visit::releasePeer() {
    m_sessionTimer.stop();
    if (m_socket) {
        m_socket->disconnect(this);
        m_socket->abort();
        m_socket->deleteLater();
        m_socket = nullptr;
    }
    m_nonce.clear();
}

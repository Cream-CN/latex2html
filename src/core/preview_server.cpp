// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#include "preview_server.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHostAddress>
#include <QMimeDatabase>
#include <QTcpSocket>
#include <QUrl>

namespace l2h {

PreviewServer *PreviewServer::instance()
{
    static PreviewServer *server = new PreviewServer(QCoreApplication::instance());
    return server;
}

PreviewServer::PreviewServer(QObject *parent)
    : QObject(parent)
{
    m_server.setParent(this);
    connect(&m_server, &QTcpServer::newConnection, this, [this]() {
        while (m_server.hasPendingConnections()) {
            QTcpSocket *socket = m_server.nextPendingConnection();
            socket->setParent(this);
            connect(socket, &QTcpSocket::readyRead, this, [this, socket]() {
                serveClient(socket);
            });
            connect(socket, &QTcpSocket::disconnected, socket, &QObject::deleteLater);
        }
    });
}

bool PreviewServer::ensureListening()
{
    if (m_server.isListening()) {
        return true;
    }
    return m_server.listen(QHostAddress::LocalHost, 0);
}

void PreviewServer::registerRoot(const QString &token, const QString &directory)
{
    const QString canonical = QFileInfo(directory).canonicalFilePath();
    if (token.isEmpty() || canonical.isEmpty() || !ensureListening()) {
        return;
    }
    m_roots.insert(token.toLower(), canonical);
}

QUrl PreviewServer::urlFor(const QString &token, const QString &fileName) const
{
    if (!m_server.isListening()) {
        return QUrl();
    }
    return QUrl(QStringLiteral("http://127.0.0.1:%1/%2/%3")
                    .arg(m_server.serverPort())
                    .arg(token.toLower(), fileName));
}

void PreviewServer::serveClient(QTcpSocket *socket)
{
    const QByteArray incoming = socket->property("pendingData").toByteArray() + socket->readAll();
    const int headerEnd = incoming.indexOf("\r\n\r\n");
    if (headerEnd < 0) {
        if (incoming.size() < 32768) {
            socket->setProperty("pendingData", incoming);
        } else {
            socket->disconnectFromHost();
        }
        return;
    }

    const QList<QByteArray> requestLines = incoming.left(headerEnd).split('\n');
    if (requestLines.isEmpty()) {
        socket->disconnectFromHost();
        return;
    }
    const QList<QByteArray> requestLine = requestLines.first().trimmed().split(' ');
    const QByteArray method = requestLine.value(0);
    const QByteArray rawTarget = requestLine.value(1);
    if (method != QByteArrayLiteral("GET") && method != QByteArrayLiteral("HEAD")) {
        socket->write("HTTP/1.1 405 Method Not Allowed\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        socket->disconnectFromHost();
        return;
    }

    QUrl targetUrl = QUrl::fromEncoded(rawTarget);
    const QString token = targetUrl.path(QUrl::FullyEncoded).section(QLatin1Char('/'), 1, 1).toLower();
    const QString relPath = QUrl::fromPercentEncoding(
                                targetUrl.path(QUrl::FullyEncoded).section(QLatin1Char('/'), 2).toUtf8());
    const QString rootDir = m_roots.value(token);
    const QString cleanRel = QDir::cleanPath(relPath);
    const QString candidate = QDir(rootDir).absoluteFilePath(cleanRel);
    const QFileInfo info(candidate);
    const QString canonicalFile = info.canonicalFilePath();
    const bool valid = !rootDir.isEmpty() && info.isFile() && !canonicalFile.isEmpty()
        && canonicalFile.startsWith(rootDir + QLatin1Char('/'));

    if (!valid) {
        socket->write("HTTP/1.1 404 Not Found\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        socket->disconnectFromHost();
        return;
    }

    QFile file(canonicalFile);
    if (!file.open(QIODevice::ReadOnly)) {
        socket->write("HTTP/1.1 403 Forbidden\r\nConnection: close\r\nContent-Length: 0\r\n\r\n");
        socket->disconnectFromHost();
        return;
    }
    const QByteArray body = file.readAll();
    const QString suffix = info.suffix().toLower();
    QByteArray mime;
    if (suffix == QLatin1String("js")) {
        mime = "text/javascript";
    } else if (suffix == QLatin1String("css")) {
        mime = "text/css";
    } else if (suffix == QLatin1String("html") || suffix == QLatin1String("htm")) {
        mime = "text/html";
    } else if (suffix == QLatin1String("svg")) {
        mime = "image/svg+xml";
    } else {
        mime = QMimeDatabase().mimeTypeForFile(canonicalFile).name().toLatin1();
    }
    if (mime.startsWith("text/") || mime == QByteArrayLiteral("application/json")) {
        mime += "; charset=utf-8";
    }

    QByteArray header = QByteArrayLiteral("HTTP/1.1 200 OK\r\nContent-Type: ")
        + mime
        + QByteArrayLiteral("\r\nContent-Length: ")
        + QByteArray::number(body.size())
        + QByteArrayLiteral("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n");
    socket->write(header);
    if (method != QByteArrayLiteral("HEAD")) {
        socket->write(body);
    }
    socket->disconnectFromHost();
}

} // namespace l2h

// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include <QHash>
#include <QObject>
#include <QTcpServer>
#include <QUrl>

class QTcpSocket;

namespace l2h {

// 在本机回环地址上提供只读预览文件，避免 file:// 下本地脚本与 MathJax 子模块被拦截。
class PreviewServer : public QObject
{
    Q_OBJECT
public:
    static PreviewServer *instance();

    void registerRoot(const QString &token, const QString &directory);
    QUrl urlFor(const QString &token, const QString &fileName) const;

private:
    explicit PreviewServer(QObject *parent = nullptr);
    bool ensureListening();
    void serveClient(QTcpSocket *socket);

    QTcpServer m_server;
    QHash<QString, QString> m_roots;
};

} // namespace l2h

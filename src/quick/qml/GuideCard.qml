// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
import QtQuick

Rectangle {
    property string title: ""
    property string body: ""

    implicitHeight: 64
    radius: 8
    color: "#ffffff"
    border.color: "#e5e7eb"
    border.width: 1

    Column {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.verticalCenter: parent.verticalCenter
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        spacing: 3
        Text {
            text: parent.parent.title
            font.pixelSize: 13
            font.bold: true
            color: "#1f2328"
        }
        Text {
            width: parent.width
            text: parent.parent.body
            wrapMode: Text.Wrap
            font.pixelSize: 12
            color: "#57606a"
        }
    }
}

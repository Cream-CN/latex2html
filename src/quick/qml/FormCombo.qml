// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls

ComboBox {
    id: control
    property var options: []

    model: options
    leftPadding: 7
    rightPadding: 24
    topPadding: 4
    bottomPadding: 4
    implicitHeight: 32
    font.pixelSize: 13

    contentItem: Text {
        text: control.currentText
        font: control.font
        color: "#1f2328"
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    indicator: Text {
        x: control.width - width - 8
        y: (control.height - height) / 2
        text: "\u25be"
        color: "#57606a"
        font.pixelSize: 12
    }

    background: Rectangle {
        radius: 5
        color: "#ffffff"
        border.width: 1
        border.color: control.activeFocus ? "#2563eb" : "#d0d7de"
    }
}

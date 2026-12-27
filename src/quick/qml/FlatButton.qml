// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls

Button {
    id: button
    property bool primaryStyle: false

    leftPadding: 10
    rightPadding: 10
    topPadding: 5
    bottomPadding: 5
    implicitHeight: Math.max(32, contentItem.implicitHeight + topPadding + bottomPadding)
    font.pixelSize: 13

    contentItem: Text {
        text: button.text
        font: button.font
        color: !button.enabled ? "#8c959f"
            : (button.primaryStyle ? "#ffffff" : (button.checked ? "#1d4ed8" : "#1f2328"))
        horizontalAlignment: Text.AlignHCenter
        verticalAlignment: Text.AlignVCenter
        elide: Text.ElideRight
    }

    background: Rectangle {
        radius: 6
        color: !button.enabled ? "#f6f8fa"
            : (button.primaryStyle ? (button.hovered ? "#1d4ed8" : "#2563eb")
               : (button.checked ? "#e8f0fe" : (button.hovered ? "#f3f4f6" : "#ffffff")))
        border.width: 1
        border.color: button.primaryStyle
            ? (button.enabled ? "#2563eb" : "#93c5fd")
            : (button.checked ? "#93c5fd" : "#d0d7de")
        opacity: button.primaryStyle && !button.enabled ? 0.8 : 1.0
    }
}

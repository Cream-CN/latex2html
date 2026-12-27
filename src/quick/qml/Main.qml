// Copyright (C) 2026 latex2html contributors
// SPDX-License-Identifier: GPL-3.0-only
import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import QtWebEngine

ApplicationWindow {
    id: root
    objectName: "mainRoot"
    visible: true
    width: 1440
    height: 900
    minimumWidth: 1080
    minimumHeight: 680
    title: uiBridge.labels.appTitle
    color: "#f5f6f8"

    property bool previewTabActive: true
    property bool findOpen: false
    property bool syncingFromController: false
    property real leftPanelWidth: 300
    property real centerPanelWidth: Math.max(320, Math.round((panelsArea.width - leftPanelWidth - 16) * 0.455))
    property string modalKind: ""
    property string modalTitle: ""
    property string modalBody: ""
    property string licenseDocKey: "summary"

    Shortcut { sequence: "Ctrl+O"; onActivated: uiBridge.openTexFile() }
    Shortcut { sequence: "Ctrl+S"; onActivated: uiBridge.saveSource(false) }
    Shortcut { sequence: "Ctrl+Shift+S"; onActivated: uiBridge.saveSource(true) }
    Shortcut { sequence: "Ctrl+Enter"; onActivated: appController.convertNow() }
    Shortcut { sequence: "Ctrl+E"; onActivated: uiBridge.exportHtml() }
    Shortcut {
        sequence: "Ctrl+F"
        onActivated: {
            root.findOpen = true
            findField.forceActiveFocus()
        }
    }

    Connections {
        target: uiBridge
        function onPreviewScriptRequested(script, token) {
            previewView.runJavaScript(script, function(result) {
                uiBridge.receivePreviewScriptResult(token, result)
            })
        }
        function onNoticeRequested(title, message) {
            root.openModal("notice", title, message)
        }
    }

    Connections {
        target: appController
        function onReloadPreviewRequested() {
            previewView.reload()
        }
        function onSourceTextChanged() {
            if (codeArea.text !== appController.sourceText) {
                root.syncingFromController = true
                const savedPos = codeArea.cursorPosition
                codeArea.text = appController.sourceText
                codeArea.cursorPosition = Math.min(savedPos, codeArea.length)
                root.syncingFromController = false
            }
        }
    }

    Component.onCompleted: uiBridge.attachEditor(codeArea)

    function openModal(kind, title, body) {
        modalKind = kind
        modalTitle = title
        modalBody = body
        licenseDocKey = "summary"
    }

    function selectLicenseDoc(key) {
        licenseDocKey = key
        modalBody = key === "summary" ? uiBridge.labels.licenseSummaryText : appController.bundledLicenseText(key)
    }

    function insertSnippet(index) {
        const selected = codeArea.selectedText
        const text = uiBridge.snippetForSelection(index, selected)
        const start = codeArea.selectionStart
        codeArea.remove(codeArea.selectionStart, codeArea.selectionEnd)
        codeArea.insert(start, text)
        codeArea.select(start, start + text.length)
        codeArea.forceActiveFocus()
    }

    function findNextInEditor() {
        const needle = findField.text
        if (needle.length === 0) {
            return false
        }
        const source = codeArea.text
        let from = codeArea.cursorPosition
        if (codeArea.selectedText === needle) {
            from = codeArea.selectionEnd
        }
        let pos = source.indexOf(needle, from)
        if (pos < 0) {
            pos = source.indexOf(needle, 0)
        }
        if (pos < 0) {
            return false
        }
        codeArea.select(pos, pos + needle.length)
        codeArea.forceActiveFocus()
        return true
    }

    function replaceOneInEditor() {
        if (findField.text.length === 0) {
            return
        }
        if (codeArea.selectedText === findField.text) {
            const start = codeArea.selectionStart
            codeArea.remove(codeArea.selectionStart, codeArea.selectionEnd)
            codeArea.insert(start, replaceField.text)
            codeArea.cursorPosition = start + replaceField.text.length
        }
        findNextInEditor()
    }

    function replaceAllInEditor() {
        if (findField.text.length === 0) {
            return
        }
        const next = codeArea.text.split(findField.text).join(replaceField.text)
        if (next !== appController.sourceText) {
            appController.sourceText = next
        }
    }

    function toggleFindBar() {
        root.findOpen = !root.findOpen
        if (root.findOpen) {
            findField.forceActiveFocus()
        }
    }

    function closeFindBar() {
        root.findOpen = false
        codeArea.select(codeArea.cursorPosition, codeArea.cursorPosition)
        codeArea.forceActiveFocus()
    }

    FontMetrics {
        id: lineMetrics
        font: codeArea.font
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 52
            color: "#ffffff"
            border.color: "#e5e7eb"
            border.width: 0
            Rectangle { anchors.bottom: parent.bottom; width: parent.width; height: 1; color: "#e5e7eb" }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 8
                Text {
                    text: uiBridge.labels.appTitle
                    font.pixelSize: 16
                    font.bold: true
                    color: "#1f2328"
                }
                Item { Layout.fillWidth: true }
                FlatButton {
                    objectName: "btnOpen"
                    text: uiBridge.labels.openTex
                    onClicked: uiBridge.openTexFile()
                }
                FlatButton {
                    objectName: "btnSave"
                    text: uiBridge.labels.saveSource
                    onClicked: uiBridge.saveSource(false)
                }
                FlatButton {
                    objectName: "btnHelp"
                    text: uiBridge.labels.userGuide
                    onClicked: root.openModal("help", uiBridge.labels.userGuide, uiBridge.labels.helpText)
                }
                FlatButton {
                    objectName: "btnAbout"
                    text: uiBridge.labels.aboutLicense
                    onClicked: root.openModal("about", uiBridge.labels.aboutLicense, uiBridge.labels.licenseSummaryText)
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 72
            RowLayout {
                x: 16
                y: 4
                width: parent.width - 32
                height: 64
                spacing: 12
                GuideCard {
                    objectName: "guideCard0"
                    title: uiBridge.labels.guideTitle1
                    body: uiBridge.labels.guideBody1
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                }
                GuideCard {
                    objectName: "guideCard1"
                    title: uiBridge.labels.guideTitle2
                    body: uiBridge.labels.guideBody2
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                }
                GuideCard {
                    objectName: "guideCard2"
                    title: uiBridge.labels.guideTitle3
                    body: uiBridge.labels.guideBody3
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                }
            }
        }

        Item {
            id: panelsArea
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.leftMargin: 16
            Layout.rightMargin: 16
            Layout.bottomMargin: 4

            Row {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    id: leftPanel
                    objectName: "leftPanel"
                    width: root.leftPanelWidth
                    height: parent.height
                    radius: 8
                    color: "#ffffff"
                    border.color: "#dfe3e8"
                    border.width: 1

                    Item {
                        anchors.fill: parent
                        anchors.margins: 1

                        Item {
                            id: leftHeader
                            x: 0; y: 0; width: parent.width; height: 44
                            Text {
                                anchors.left: parent.left
                                anchors.leftMargin: 14
                                anchors.verticalCenter: parent.verticalCenter
                                text: uiBridge.labels.panelWhat
                                font.pixelSize: 15
                                font.bold: true
                                color: "#1f2328"
                            }
                        }

                        Flickable {
                            id: leftScroll
                            y: 44
                            width: parent.width
                            height: parent.height - 44 - leftActions.height
                            clip: true
                            flickableDirection: Flickable.VerticalFlick
                            boundsBehavior: Flickable.StopAtBounds
                            contentWidth: width
                            contentHeight: leftColumn.implicitHeight + 12

                            Column {
                                id: leftColumn
                                x: 12
                                y: 2
                                width: parent.width - 24
                                spacing: 8

                                Rectangle {
                                    width: parent.width
                                    height: inputColumn.implicitHeight + 20
                                    radius: 6
                                    border.color: "#e5e7eb"
                                    border.width: 1
                                    color: "#ffffff"
                                    Column {
                                        id: inputColumn
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 10
                                        spacing: 8
                                        Text { text: "输入来源"; font.pixelSize: 13; font.bold: true; color: "#1f2328" }
                                        Text {
                                            width: parent.width
                                            text: "文件标题和当前修改状态显示在中间上方。"
                                            wrapMode: Text.Wrap
                                            font.pixelSize: 12
                                            color: "#57606a"
                                        }
                                        RowLayout {
                                            width: parent.width
                                            spacing: 8
                                            FlatButton {
                                                text: "选择 .tex 文件"
                                                Layout.fillWidth: true
                                                onClicked: uiBridge.openTexFile()
                                            }
                                            FlatButton {
                                                text: "载入示例"
                                                Layout.fillWidth: true
                                                onClicked: appController.loadSample()
                                            }
                                        }
                                    }
                                }

                                Rectangle {
                                    width: parent.width
                                    height: settingsColumn.implicitHeight + 20
                                    radius: 6
                                    border.color: "#e5e7eb"
                                    border.width: 1
                                    color: "#ffffff"
                                    ColumnLayout {
                                        id: settingsColumn
                                        anchors.left: parent.left
                                        anchors.right: parent.right
                                        anchors.top: parent.top
                                        anchors.margins: 10
                                        spacing: 8

                                        Text { text: "转换设置"; font.pixelSize: 13; font.bold: true; color: "#1f2328" }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Text { text: "转换工具"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 66 }
                                            FormCombo {
                                                objectName: "engineCombo"
                                                options: uiBridge.labels.engineNames
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                Binding on currentIndex { value: appController.engineIndex }
                                                onActivated: appController.engineIndex = currentIndex
                                            }
                                        }

                                        Text {
                                            Layout.fillWidth: true
                                            text: appController.backendStatus
                                            wrapMode: Text.Wrap
                                            font.pixelSize: 12
                                            color: appController.backendAvailable ? "#1a7f37" : "#b42318"
                                        }

                                        ColumnLayout {
                                            Layout.fillWidth: true
                                            visible: appController.engineIndex === 2
                                            spacing: 4
                                            TextField {
                                                Layout.fillWidth: true
                                                placeholderText: "pandoc {input} -t html5 -s -o {output}"
                                                text: appController.customCommand
                                                onTextEdited: appController.customCommand = text
                                            }
                                            Text {
                                                Layout.fillWidth: true
                                                text: "可用占位符：{input}、{output}、{workdir}"
                                                wrapMode: Text.Wrap
                                                font.pixelSize: 12
                                                color: "#57606a"
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Text { text: "公式显示"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 66 }
                                            FormCombo {
                                                objectName: "mathCombo"
                                                options: uiBridge.labels.mathNames
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                Binding on currentIndex { value: appController.mathIndex }
                                                onActivated: appController.mathIndex = currentIndex
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Text { text: "页面样式"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 66 }
                                            FormCombo {
                                                objectName: "styleCombo"
                                                options: uiBridge.labels.styleNames
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                Binding on currentIndex { value: appController.styleIndex }
                                                onActivated: appController.styleIndex = currentIndex
                                            }
                                        }

                                        RowLayout {
                                            Layout.fillWidth: true
                                            spacing: 6
                                            Text { text: "自定义 CSS"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 66 }
                                            TextField {
                                                Layout.fillWidth: true
                                                Layout.minimumWidth: 0
                                                readOnly: true
                                                placeholderText: "未选择"
                                                text: appController.customCssPath
                                                font.pixelSize: 12
                                                leftPadding: 6
                                                rightPadding: 6
                                            }
                                            FlatButton { text: "选择"; onClicked: uiBridge.chooseCustomCss() }
                                            FlatButton { text: "清除"; onClicked: appController.customCssPath = "" }
                                        }

                                        CheckBox {
                                            text: "停止输入 1 秒后自动转换"
                                            font.pixelSize: 12
                                            Binding on checked { value: appController.autoPreview }
                                            onClicked: appController.autoPreview = checked
                                        }

                                        CheckBox {
                                            text: "导出为单个 HTML 文件"
                                            font.pixelSize: 12
                                            Binding on checked { value: appController.singleFileExport }
                                            onClicked: appController.singleFileExport = checked
                                        }
                                    }
                                }
                            }
                        }

                        ColumnLayout {
                            id: leftActions
                            anchors.left: parent.left
                            anchors.right: parent.right
                            anchors.bottom: parent.bottom
                            anchors.margins: 12
                            spacing: 8
                            FlatButton {
                                objectName: "btnConvert"
                                primaryStyle: true
                                text: uiBridge.labels.convertPreview
                                Layout.fillWidth: true
                                implicitHeight: 36
                                enabled: !appController.busy
                                onClicked: appController.convertNow()
                            }
                            RowLayout {
                                Layout.fillWidth: true
                                spacing: 8
                                FlatButton {
                                    objectName: "btnStop"
                                    text: uiBridge.labels.stop
                                    enabled: appController.busy
                                    onClicked: appController.cancelConversion()
                                }
                                FlatButton {
                                    objectName: "btnExport"
                                    text: uiBridge.labels.exportHtml
                                    Layout.fillWidth: true
                                    onClicked: uiBridge.exportHtml()
                                }
                            }
                        }
                    }
                }

                Item {
                    width: 8
                    height: parent.height
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.SplitHCursor
                        property real startX: 0
                        property real startWidth: 0
                        onPressed: function(mouse) { startX = mapToItem(root.contentItem, mouse.x, 0).x; startWidth = root.leftPanelWidth }
                        onPositionChanged: function(mouse) {
                            const nowX = mapToItem(root.contentItem, mouse.x, 0).x
                            root.leftPanelWidth = Math.max(280, Math.min(380, startWidth + nowX - startX))
                        }
                    }
                }

                Rectangle {
                    id: centerPanel
                    objectName: "centerPanel"
                    width: Math.max(320, root.centerPanelWidth)
                    height: parent.height
                    radius: 8
                    color: "#ffffff"
                    border.color: "#dfe3e8"
                    border.width: 1

                    Item {
                        anchors.fill: parent
                        anchors.margins: 1

                        Item {
                            id: centerHeader
                            x: 0; y: 0; width: parent.width; height: 44
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 10
                                Text { text: uiBridge.labels.panelEdit; font.pixelSize: 15; font.bold: true; color: "#1f2328" }
                                Text {
                                    Layout.fillWidth: true
                                    text: appController.documentTitle
                                    elide: Text.ElideMiddle
                                    font.pixelSize: 12
                                    color: "#57606a"
                                }
                            }
                        }

                        RowLayout {
                            id: centerToolbar
                            y: 44
                            x: 10
                            width: parent.width - 20
                            height: 34
                            spacing: 6
                            FlatButton { text: "撤销"; enabled: codeArea.canUndo; onClicked: codeArea.undo() }
                            FlatButton { text: "重做"; enabled: codeArea.canRedo; onClicked: codeArea.redo() }
                            FlatButton { text: "插入 ▾"; onClicked: insertMenu.open() }
                            Item { Layout.fillWidth: true }
                            FlatButton {
                                objectName: "findToggleButton"
                                text: "查找替换"
                                checkable: true
                                checked: root.findOpen
                                onClicked: root.toggleFindBar()
                            }
                        }

                        Menu {
                            id: insertMenu
                            y: 34
                            Repeater {
                                model: uiBridge.labels.snippetNames
                                MenuItem {
                                    property int itemIndex: index
                                    text: modelData
                                    onTriggered: root.insertSnippet(itemIndex)
                                }
                            }
                        }

                        Rectangle {
                            id: findBar
                            objectName: "findBar"
                            y: 84
                            width: parent.width
                            height: root.findOpen ? 80 : 0
                            visible: root.findOpen
                            clip: true
                            color: "#fafbfc"
                            border.color: "#e5e7eb"
                            border.width: 0
                            Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: "#e5e7eb" }
                            ColumnLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                anchors.topMargin: 4
                                anchors.bottomMargin: 8
                                spacing: 6

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text { text: "查找"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 44 }
                                    TextField {
                                        id: findField
                                        objectName: "findField"
                                        placeholderText: "查找"
                                        font.pixelSize: 13
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 80
                                        onAccepted: root.findNextInEditor()
                                    }
                                    FlatButton {
                                        objectName: "findNextButton"
                                        text: "下一个"
                                        onClicked: root.findNextInEditor()
                                    }
                                    FlatButton {
                                        text: "关闭"
                                        onClicked: root.closeFindBar()
                                    }
                                }

                                RowLayout {
                                    Layout.fillWidth: true
                                    spacing: 6
                                    Text { text: "替换为"; font.pixelSize: 13; color: "#1f2328"; Layout.preferredWidth: 44 }
                                    TextField {
                                        id: replaceField
                                        objectName: "replaceField"
                                        placeholderText: "替换为"
                                        font.pixelSize: 13
                                        Layout.fillWidth: true
                                        Layout.minimumWidth: 80
                                        onAccepted: root.replaceOneInEditor()
                                    }
                                    FlatButton {
                                        objectName: "replaceButton"
                                        text: "替换"
                                        onClicked: root.replaceOneInEditor()
                                    }
                                    FlatButton {
                                        objectName: "replaceAllButton"
                                        text: "全部替换"
                                        onClicked: root.replaceAllInEditor()
                                    }
                                }
                            }
                        }

                        Item {
                            id: editorArea
                            y: 84 + (root.findOpen ? 80 : 0)
                            width: parent.width
                            height: parent.height - y - 28
                            clip: true

                            Flickable {
                                id: editorFlick
                                anchors.fill: parent
                                contentWidth: Math.max(width, codeArea.implicitWidth)
                                contentHeight: Math.max(height, codeArea.implicitHeight)
                                boundsBehavior: Flickable.StopAtBounds
                                clip: true

                                Rectangle {
                                    x: 36
                                    y: codeArea.topPadding + (appController.cursorLine - 1) * lineMetrics.height - editorFlick.contentY
                                    width: editorFlick.width - 36
                                    height: lineMetrics.height
                                    color: "#eef4ff"
                                }

                                TextArea {
                                    id: codeArea
                                    objectName: "codeEditor"
                                    width: Math.max(editorFlick.width, implicitWidth)
                                    wrapMode: TextEdit.NoWrap
                                    selectByMouse: true
                                    persistentSelection: true
                                    leftPadding: 44
                                    rightPadding: 12
                                    topPadding: 8
                                    bottomPadding: 8
                                    font.family: "Noto Sans Mono CJK SC"
                                    font.pixelSize: 13
                                    color: "#1f2328"
                                    selectionColor: "#b6d7ff"
                                    selectedTextColor: "#1f2328"
                                    background: Rectangle { color: "transparent" }

                                    onTextChanged: {
                                        if (!root.syncingFromController) {
                                            appController.sourceText = text
                                        }
                                    }
                                    onCursorPositionChanged: {
                                        const before = text.slice(0, cursorPosition)
                                        appController.cursorLine = before.split("\n").length
                                    }
                                }

                                ScrollBar.vertical: ScrollBar {
                                    policy: ScrollBar.AsNeeded
                                }
                                ScrollBar.horizontal: ScrollBar {
                                    policy: ScrollBar.AsNeeded
                                }
                            }

                            Item {
                                x: 0; y: 0; width: 36; height: parent.height
                                clip: true
                                Rectangle { anchors.fill: parent; color: "#f6f8fa" }
                                Repeater {
                                    objectName: "lineNumberRepeater"
                                    model: appController.lineCount
                                    delegate: Text {
                                        text: index + 1
                                        x: 2
                                        y: codeArea.topPadding + index * lineMetrics.height - editorFlick.contentY
                                        width: 28
                                        height: lineMetrics.height
                                        horizontalAlignment: Text.AlignRight
                                        verticalAlignment: Text.AlignVCenter
                                        font.family: codeArea.font.family
                                        font.pixelSize: 11
                                        color: (index + 1) === appController.cursorLine ? "#1f6feb" : "#6e7781"
                                        font.bold: (index + 1) === appController.cursorLine
                                    }
                                }
                            }
                        }

                        Item {
                            x: 0
                            y: parent.height - 28
                            width: parent.width
                            height: 28
                            Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: "#e5e7eb" }
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 10
                                anchors.rightMargin: 10
                                Text {
                                    objectName: "cursorPosLabel"
                                    text: "第 " + appController.cursorLine + " 行，共 " + appController.lineCount + " 行"
                                    font.pixelSize: 12
                                    color: "#57606a"
                                }
                                Item { Layout.fillWidth: true }
                                Text { text: "UTF-8"; font.pixelSize: 12; color: "#57606a" }
                            }
                        }
                    }
                }

                Item {
                    width: 8
                    height: parent.height
                    MouseArea {
                        anchors.fill: parent
                        cursorShape: Qt.SplitHCursor
                        property real startX: 0
                        property real startWidth: 0
                        onPressed: function(mouse) { startX = mapToItem(root.contentItem, mouse.x, 0).x; startWidth = root.centerPanelWidth }
                        onPositionChanged: function(mouse) {
                            const nowX = mapToItem(root.contentItem, mouse.x, 0).x
                            const maxCenter = panelsArea.width - root.leftPanelWidth - 16 - 360
                            root.centerPanelWidth = Math.max(320, Math.min(maxCenter, startWidth + nowX - startX))
                        }
                    }
                }

                Rectangle {
                    id: rightPanel
                    objectName: "rightPanel"
                    width: Math.max(360, panelsArea.width - root.leftPanelWidth - root.centerPanelWidth - 16)
                    height: parent.height
                    radius: 8
                    color: "#ffffff"
                    border.color: "#dfe3e8"
                    border.width: 1

                    Item {
                        anchors.fill: parent
                        anchors.margins: 1

                        Item {
                            id: rightHeader
                            x: 0; y: 0; width: parent.width; height: 44
                            RowLayout {
                                anchors.fill: parent
                                anchors.leftMargin: 12
                                anchors.rightMargin: 12
                                spacing: 6
                                Text { text: uiBridge.labels.panelDo; font.pixelSize: 15; font.bold: true; color: "#1f2328" }
                                Item { Layout.fillWidth: true }
                                FlatButton {
                                    objectName: "previewTabButton"
                                    text: uiBridge.labels.previewTab
                                    checkable: true
                                    checked: root.previewTabActive
                                    onClicked: root.previewTabActive = true
                                }
                                FlatButton {
                                    objectName: "logTabButton"
                                    text: uiBridge.labels.logTab
                                    checkable: true
                                    checked: !root.previewTabActive
                                    onClicked: root.previewTabActive = false
                                }
                            }
                        }

                        RowLayout {
                            id: rightToolbar
                            y: 44
                            x: 10
                            width: parent.width - 20
                            height: 34
                            spacing: 6
                            FlatButton { objectName: "zoomOutButton"; text: "缩小"; onClicked: appController.zoomOut() }
                            FlatButton { objectName: "zoomInButton"; text: "放大"; onClicked: appController.zoomIn() }
                            Text {
                                objectName: "zoomLabel"
                                text: Math.round(appController.zoomFactor * 100) + "%"
                                Layout.preferredWidth: 40
                                horizontalAlignment: Text.AlignHCenter
                                font.pixelSize: 12
                                color: "#57606a"
                            }
                            FlatButton { text: uiBridge.labels.reloadPreview; onClicked: appController.refreshPreview() }
                            FlatButton { text: uiBridge.labels.openBrowser; onClicked: appController.openInBrowser() }
                            Item { Layout.fillWidth: true }
                        }

                        Item {
                            id: previewStack
                            objectName: "previewStack"
                            y: 84
                            width: parent.width
                            height: parent.height - 84
                            clip: true

                            WebEngineView {
                                id: previewView
                                objectName: "previewView"
                                anchors.fill: parent
                                url: appController.previewUrl
                                zoomFactor: appController.zoomFactor
                                visible: root.previewTabActive
                                settings.localContentCanAccessRemoteUrls: true
                                settings.localContentCanAccessFileUrls: true

                                onNavigationRequested: function(request) {
                                    if (request.navigationType === WebEngineNavigationRequest.LinkClickedNavigation) {
                                        const target = request.requestedUrl.toString()
                                        if (target.indexOf("http://") === 0 || target.indexOf("https://") === 0) {
                                            request.action = WebEngineNavigationRequest.IgnoreRequest
                                            Qt.openUrlExternally(request.requestedUrl)
                                        }
                                    }
                                }
                            }

                            ScrollView {
                                anchors.fill: parent
                                visible: !root.previewTabActive

                                TextArea {
                                    id: logArea
                                    objectName: "logView"
                                    readOnly: true
                                    text: appController.logText
                                    wrapMode: TextEdit.NoWrap
                                    font.family: "Noto Sans Mono CJK SC"
                                    font.pixelSize: 12
                                    color: "#1f2328"
                                    background: Rectangle { color: "#ffffff" }
                                    onTextChanged: cursorPosition = length
                                }
                            }
                        }
                    }
                }
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 30
            color: "#f6f8fa"
            border.color: "#e5e7eb"
            border.width: 0
            Rectangle { anchors.top: parent.top; width: parent.width; height: 1; color: "#e5e7eb" }
            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 16
                anchors.rightMargin: 16
                spacing: 12
                Text {
                    objectName: "statusLabel"
                    Layout.fillWidth: true
                    text: appController.statusText
                    elide: Text.ElideRight
                    font.pixelSize: 12
                    color: "#1f2328"
                }
                Text { text: uiBridge.labels.shortcutHint; font.pixelSize: 12; color: "#57606a" }
            }
        }
    }

    Rectangle {
        anchors.fill: parent
        visible: root.modalKind !== ""
        color: "#66000000"
        z: 100

        MouseArea { anchors.fill: parent }

        Rectangle {
            anchors.centerIn: parent
            width: Math.min(760, root.width - 80)
            height: Math.min(600, root.height - 80)
            radius: 8
            color: "#ffffff"
            border.color: "#d0d7de"
            border.width: 1

            ColumnLayout {
                anchors.fill: parent
                anchors.margins: 16
                spacing: 12

                RowLayout {
                    Layout.fillWidth: true
                    Text {
                        Layout.fillWidth: true
                        text: root.modalTitle
                        font.pixelSize: 16
                        font.bold: true
                        color: "#1f2328"
                    }
                    FlatButton {
                        objectName: "modalCloseButton"
                        text: "关闭"
                        onClicked: root.modalKind = ""
                    }
                }

                Flow {
                    Layout.fillWidth: true
                    visible: root.modalKind === "about"
                    spacing: 8

                    FlatButton {
                        objectName: "licenseDocSummary"
                        text: "许可摘要"
                        checkable: true
                        checked: root.licenseDocKey === "summary"
                        onClicked: root.selectLicenseDoc("summary")
                    }
                    FlatButton {
                        objectName: "licenseDocNotices"
                        text: "第三方清单"
                        checkable: true
                        checked: root.licenseDocKey === "notices"
                        onClicked: root.selectLicenseDoc("notices")
                    }
                    FlatButton {
                        objectName: "licenseDocGpl3"
                        text: "GPL-3.0"
                        checkable: true
                        checked: root.licenseDocKey === "gpl3"
                        onClicked: root.selectLicenseDoc("gpl3")
                    }
                    FlatButton {
                        objectName: "licenseDocLgpl3"
                        text: "LGPL-3.0"
                        checkable: true
                        checked: root.licenseDocKey === "lgpl3"
                        onClicked: root.selectLicenseDoc("lgpl3")
                    }
                    FlatButton {
                        objectName: "licenseDocGpl2"
                        text: "GPL-2.0"
                        checkable: true
                        checked: root.licenseDocKey === "gpl2"
                        onClicked: root.selectLicenseDoc("gpl2")
                    }
                    FlatButton {
                        objectName: "licenseDocApache"
                        text: "Apache-2.0"
                        checkable: true
                        checked: root.licenseDocKey === "apache2"
                        onClicked: root.selectLicenseDoc("apache2")
                    }
                }

                ScrollView {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    clip: true

                    TextArea {
                        id: modalTextArea
                        objectName: "modalTextArea"
                        text: root.modalBody
                        readOnly: true
                        wrapMode: TextEdit.Wrap
                        selectByMouse: true
                        font.pixelSize: 14
                        color: "#1f2328"
                        background: Rectangle { color: "#ffffff" }
                    }
                }
            }
        }
    }
}

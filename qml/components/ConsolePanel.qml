import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0
import ContestIDE.Backend 1.0

Rectangle {
    id: root
    color: Theme.panelBackground

    function scrollToBottom() {
        outputFlick.contentY = Math.max(0, outputFlick.contentHeight - outputFlick.height)
    }

    function copyAll() {
        if (outputArea.text.length === 0)
            return
        outputArea.selectAll()
        outputArea.copy()
        outputArea.deselect()
    }

    function statusColor() {
        if (App.running) {
            switch (App.runStateKey) {
            case "starting":
            case "running":
                return Theme.accent
            case "failed":
                return Theme.error
            case "stopped":
                return Theme.warning
            case "finished":
                return App.runExitCode === 0 ? Theme.success : Theme.error
            default:
                return Theme.textMuted
            }
        }
        switch (App.compileStateKey) {
        case "compiling":
            return Theme.accent
        case "failed":
            return Theme.error
        case "canceled":
            return Theme.warning
        case "success":
            return App.buildFresh ? Theme.success : Theme.warning
        default:
            return Theme.textMuted
        }
    }

    function statusText() {
        if (App.running)
            return App.runStatusText
        if (App.compiling)
            return "编译中…"
        return App.compileStatusText
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.consoleHeaderHeight
            color: Theme.panelBackground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 10
                spacing: 8

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    color: root.statusColor()
                    Layout.alignment: Qt.AlignVCenter

                    Behavior on color {
                        ColorAnimation { duration: Theme.durationNormal }
                    }
                }

                Text {
                    text: "运行控制台"
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    font.weight: Font.Medium
                    Layout.alignment: Qt.AlignVCenter
                }

                Text {
                    text: root.statusText()
                    color: root.statusColor()
                    font.pixelSize: 11
                    Layout.alignment: Qt.AlignVCenter

                    Behavior on color {
                        ColorAnimation { duration: Theme.durationNormal }
                    }
                }

                Text {
                    visible: App.consoleTruncated
                    text: "输出已截断"
                    color: Theme.warning
                    font.pixelSize: 11
                    Layout.alignment: Qt.AlignVCenter
                }

                Item { Layout.fillWidth: true }

                ActionButton {
                    text: "复制"
                    compact: true
                    enabled: outputArea.text.length > 0
                    onClicked: root.copyAll()
                }

                ActionButton {
                    text: "清空"
                    compact: true
                    enabled: outputArea.text.length > 0
                    onClicked: App.clearConsole()
                }
            }
        }

        Item {
            Layout.fillWidth: true
            Layout.fillHeight: true

            Flickable {
                id: outputFlick
                anchors.fill: parent
                clip: true
                boundsBehavior: Flickable.StopAtBounds
                contentWidth: width
                contentHeight: outputArea.height

                TextArea {
                    id: outputArea
                    width: outputFlick.width
                    height: Math.max(implicitHeight, outputFlick.height)

                    readOnly: true
                    selectByMouse: true
                    persistentSelection: true
                    textFormat: TextEdit.PlainText
                    wrapMode: TextEdit.Wrap
                    background: null

                    color: Theme.textPrimary
                    selectionColor: Theme.selection
                    selectedTextColor: Theme.textPrimary

                    font.family: App.monoFontFamily
                    font.pixelSize: 13

                    leftPadding: 14
                    rightPadding: 14
                    topPadding: 10
                    bottomPadding: 12
                }

                ScrollBar.vertical: ThinScrollBar {}
            }

            Text {
                anchors.centerIn: parent
                text: "编译并运行程序后，输出会显示在这里"
                color: Theme.textMuted
                font.pixelSize: 12
                visible: outputArea.text.length === 0
            }
        }

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: 46
            color: Theme.panelBackground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 12
                anchors.rightMargin: 12
                anchors.topMargin: 8
                anchors.bottomMargin: 8
                spacing: 8

                Rectangle {
                    Layout.preferredWidth: 42
                    Layout.preferredHeight: 22
                    radius: 4
                    color: Theme.surface

                    Text {
                        anchors.centerIn: parent
                        text: "stdin"
                        color: Theme.textMuted
                        font.pixelSize: 10
                        font.family: App.monoFontFamily
                    }
                }

                TextField {
                    id: inputField
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    enabled: App.running
                    placeholderText: App.running ? "输入一行数据，按 Enter 发送给程序"
                                                 : "程序运行时可在此输入数据"
                    placeholderTextColor: Theme.textMuted
                    color: Theme.textPrimary
                    selectionColor: Theme.selection
                    selectedTextColor: Theme.textPrimary
                    font.family: App.monoFontFamily
                    font.pixelSize: 13
                    selectByMouse: true
                    leftPadding: 10
                    rightPadding: 10

                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: Theme.editorBackground
                        border.width: 1
                        border.color: inputField.activeFocus ? Theme.accent : Theme.border

                        Behavior on border.color {
                            ColorAnimation { duration: Theme.durationFast }
                        }
                    }

                    onAccepted: {
                        if (!App.running)
                            return
                        App.sendInput(text)
                        text = ""
                    }
                }
            }
        }
    }

    Connections {
        target: App
        function onConsoleAppended() {
            if (outputFlick.contentY + outputFlick.height >= outputFlick.contentHeight - 48)
                Qt.callLater(root.scrollToBottom)
        }
        function onConsoleCleared() {
            outputFlick.contentY = 0
            outputFlick.contentX = 0
        }
        function onRunStateChanged() {
            if (App.running)
                inputField.text = ""
        }
    }

    Component.onCompleted: App.attachConsole(outputArea.textDocument)
}

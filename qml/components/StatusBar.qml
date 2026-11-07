import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0
import ContestIDE.Backend 1.0

Rectangle {
    id: root

    property int cursorLine: 1
    property int cursorColumn: 1

    implicitHeight: Theme.statusBarHeight
    color: Theme.panelBackground

    function compileColor() {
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

    function runColor() {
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
        anchors.rightMargin: 14
        spacing: 8

        Rectangle {
            width: 5
            height: 5
            radius: 2.5
            color: App.documentModified ? Theme.warning : Theme.textMuted
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: App.documentFileName + (App.documentModified ? " *" : "")
            color: Theme.textSecondary
            font.pixelSize: 11
            elide: Text.ElideRight
            Layout.maximumWidth: 240
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: "·"
            color: Theme.borderStrong
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: App.cppStandard
            color: Theme.textMuted
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: "·"
            color: Theme.borderStrong
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Rectangle {
            width: 5
            height: 5
            radius: 2.5
            color: root.compileColor()
            Layout.alignment: Qt.AlignVCenter

            Behavior on color {
                ColorAnimation { duration: Theme.durationNormal }
            }
        }

        Text {
            text: App.compileStatusText
            color: root.compileColor()
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter

            Behavior on color {
                ColorAnimation { duration: Theme.durationNormal }
            }
        }

        Text {
            text: "·"
            color: Theme.borderStrong
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Rectangle {
            width: 5
            height: 5
            radius: 2.5
            color: root.runColor()
            Layout.alignment: Qt.AlignVCenter

            Behavior on color {
                ColorAnimation { duration: Theme.durationNormal }
            }
        }

        Text {
            text: "运行：" + App.runStatusText
            color: root.runColor()
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter

            Behavior on color {
                ColorAnimation { duration: Theme.durationNormal }
            }
        }

        Item { Layout.fillWidth: true }

        Item {
            Layout.preferredWidth: compilerLabel.implicitWidth
            Layout.preferredHeight: 18

            Text {
                id: compilerLabel
                anchors.fill: parent
                text: App.compilerStatusText
                color: App.compilerAvailable ? Theme.textMuted : Theme.error
                font.pixelSize: 11
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: App.requestCompilerConfiguration()
            }

            HoverHandler {
                cursorShape: Qt.PointingHandCursor
            }
        }

        Text {
            text: "·"
            color: Theme.borderStrong
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: "行 " + root.cursorLine + "，列 " + root.cursorColumn
            color: Theme.textMuted
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: "UTF-8"
            color: Theme.textMuted
            font.pixelSize: 11
            Layout.alignment: Qt.AlignVCenter
        }
    }
}

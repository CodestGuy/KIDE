import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

Rectangle {
    id: bar
    readonly property bool authMenuOpen: ojSelector.authMenuOpen

    implicitHeight: Theme.topBarHeight
    color: Theme.chrome

    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        color: Theme.border
    }

    Row {
        id: navigation
        anchors.left: parent.left
        anchors.leftMargin: Theme.spacingLg
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        ActionButton {
            text: "新建"
            onClicked: App.newDocument()
        }

        ActionButton {
            text: App.compiling ? "编译中…" : "编译"
            enabled: !App.compiling && !App.running
            onClicked: App.compile()
        }

        ActionButton {
            text: App.running ? "停止" : "运行"
            danger: App.running
            onClicked: {
                if (App.running)
                    App.stop()
                else
                    App.run()
            }
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacingLg
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        Rectangle {
            width: 6
            height: 6
            radius: 2
            color: Theme.accent
            opacity: 0.9
            anchors.verticalCenter: parent.verticalCenter
        }

        Text {
            text: "KIDE"
            color: Theme.textMuted
            font.pixelSize: 12
            font.letterSpacing: 1.4
            anchors.verticalCenter: parent.verticalCenter
        }

        OJSelector {
            id: ojSelector
            anchors.verticalCenter: parent.verticalCenter
        }
    }

    // Indeterminate progress line shown only while a compilation is running.
    Rectangle {
        id: progress
        y: bar.height - 2
        width: bar.width * 0.28
        height: 2
        radius: 1
        color: Theme.accent
        opacity: 0.85
        visible: App.compiling

        NumberAnimation on x {
            from: -progress.width
            to: bar.width
            duration: 1100
            loops: Animation.Infinite
            running: App.compiling
        }
    }
}

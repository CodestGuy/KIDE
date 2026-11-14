import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

Rectangle {
    id: bar
    readonly property bool authMenuOpen: ojSelector.authMenuOpen

    signal kStarsRequested()
    signal kStarsSyncRequested()
    signal pinnacleRoadRequested()
    signal submitRequested()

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

        ActionButton {
            text: SubmissionVerdict.label
            enabled: OJ.hasProblem && SubmissionVerdict.clickEnabled
            statusColor: SubmissionVerdict.backgroundColor
            statusTextColor: SubmissionVerdict.foregroundColor
            onClicked: {
                if (!OJ.loggedIn) {
                    OJ.beginLogin()
                    return
                }
                if (SubmissionVerdict.begin(OJ.problemId, OJ.platformId))
                    bar.submitRequested()
            }
        }
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacingLg
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        KideAccountStatus {
            anchors.verticalCenter: parent.verticalCenter
            onKStarsRequested: bar.kStarsRequested()
            onPinnacleRoadRequested: bar.pinnacleRoadRequested()
        }

        OJSelector {
            id: ojSelector
            anchors.verticalCenter: parent.verticalCenter
            onSyncKStarsRequested: bar.kStarsSyncRequested()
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

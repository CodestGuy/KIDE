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
    // Deep-sea chrome: a faint wash over the window floor instead of a solid
    // slab, so the bar reads as floating above the water.
    color: Qt.rgba(0.027, 0.047, 0.078, 0.72)

    // Fading tide line under the bar.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.00; color: "transparent" }
            GradientStop { position: 0.18; color: Qt.rgba(0.43, 0.78, 0.86, 0.14) }
            GradientStop { position: 0.82; color: Qt.rgba(0.43, 0.78, 0.86, 0.14) }
            GradientStop { position: 1.00; color: "transparent" }
        }
    }

    Row {
        id: navigation
        anchors.left: parent.left
        anchors.leftMargin: 22
        anchors.verticalCenter: parent.verticalCenter
        spacing: 6

        ActionButton {
            pill: true
            text: "新建"
            onClicked: App.newDocument()
        }

        ActionButton {
            pill: true
            text: App.compiling ? "编译中…" : "编译"
            danger: App.compileFailed && !App.compiling
            enabled: !App.compiling && !App.running
            onClicked: App.compile()
        }

        ActionButton {
            pill: true
            primary: !App.running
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
            pill: true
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
        anchors.rightMargin: 22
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
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.5; color: Theme.abyssGlow }
            GradientStop { position: 1.0; color: "transparent" }
        }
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

import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Playlist rail.  It only mirrors the current Pinnacle import and delegates
// every problem change to ProblemSheet; visual hierarchy stays intentionally
// compact: one title, one progress fraction, one bar, then the list.
Rectangle {
    id: root

    property var problems: []
    property string title: ""
    property bool expanded: true
    property string activeOj: ""
    property string activeProblemId: ""
    property real expandedWidth: 250
    readonly property real collapsedWidth: 32
    property real animatedWidth: expanded ? expandedWidth : collapsedWidth
    property int solvedRevision: 0

    readonly property int totalCount: problems.length
    readonly property int completedCount: {
        // Explicit dependency on the repository revision: isSolved itself is
        // not a QML property and would not refresh the binding by itself.
        solvedRevision
        let done = 0
        for (let i = 0; i < problems.length; ++i) {
            const problem = problems[i]
            if (KideAccount.solvedProblems.isSolved(problem.oj, problem.problemId))
                ++done
        }
        return done
    }
    readonly property real progress: totalCount > 0
        ? Math.max(0, Math.min(1, completedCount / totalCount)) : 0
    readonly property color progressColor: completedCount === totalCount
        && totalCount > 0 ? Theme.success : Theme.accent

    signal problemSelected(string oj, string problemId)
    signal toggleRequested()

    implicitWidth: animatedWidth
    color: Theme.chrome
    clip: true

    gradient: Gradient {
        GradientStop { position: 0.0; color: Theme.surface }
        GradientStop { position: 1.0; color: Theme.chrome }
    }

    Behavior on animatedWidth {
        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
    }

    Connections {
        target: KideAccount.solvedProblems
        function onChanged() { root.solvedRevision++ }
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    Item {
        id: header
        visible: root.expanded
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 64
        opacity: root.expanded ? 1 : 0

        Behavior on opacity {
            NumberAnimation { duration: Theme.durationFast }
        }

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                GradientStop {
                    position: 0.0
                    color: Qt.rgba(110 / 255, 168 / 255, 254 / 255, 0.045)
                }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: 1
            color: Qt.rgba(110 / 255, 168 / 255, 254 / 255, 0.30)
        }

        Rectangle {
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.bottom: parent.bottom
            height: 1
            color: Theme.border
        }

        Rectangle {
            x: 8
            y: 12
            width: 3
            height: 18
            radius: 1.5
            color: Theme.accent
            opacity: 0.8
        }

        Text {
            id: railTitleText
            x: 18
            y: 11
            width: Math.max(20, parent.width - progressText.width - 44)
            text: root.title.length > 0 ? root.title : "题单"
            color: Theme.textPrimary
            font.pixelSize: 15
            font.family: "Microsoft YaHei UI"
            font.weight: Font.DemiBold
            elide: Text.ElideRight
        }

        Text {
            id: progressText
            anchors.right: parent.right
            anchors.rightMargin: 14
            y: 11
            text: root.completedCount + "/" + root.totalCount
            color: root.completedCount > 0 ? root.progressColor : Theme.textMuted
            font.pixelSize: 12
            font.family: "Segoe UI"
            font.weight: Font.DemiBold
        }

        Rectangle {
            id: progressTrack
            x: 14
            y: 44
            width: Math.max(20, parent.width - 28)
            height: 5
            radius: 2.5
            color: Qt.rgba(230 / 255, 234 / 255, 240 / 255, 0.08)

            Rectangle {
                width: progressTrack.width * root.progress
                height: parent.height
                radius: parent.radius
                color: root.progressColor
                opacity: root.totalCount > 0 ? 0.9 : 0

                Behavior on width {
                    NumberAnimation {
                        duration: Theme.durationNormal
                        easing.type: Easing.OutCubic
                    }
                }
            }
        }
    }

    ListView {
        id: list
        visible: root.expanded
        anchors.left: parent.left
        anchors.leftMargin: 8
        anchors.top: header.bottom
        anchors.topMargin: 6
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        anchors.right: parent.right
        anchors.rightMargin: 26
        clip: true
        spacing: 3
        model: root.problems
        boundsBehavior: Flickable.StopAtBounds

        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            width: 4
            contentItem: Rectangle {
                implicitWidth: 3
                radius: 1.5
                color: Qt.rgba(146 / 255, 155 / 255, 170 / 255, 0.45)
            }
        }

        delegate: Rectangle {
            id: row
            required property var modelData
            width: list.width
            height: 40
            radius: Theme.radiusSmall
            color: row.selected
                ? Qt.rgba(110 / 255, 168 / 255, 254 / 255, 0.13)
                : (rowMouse.containsMouse ? Theme.buttonHover : "transparent")

            Behavior on color {
                ColorAnimation { duration: Theme.durationFast }
            }

            readonly property bool selected: root.activeProblemId.length > 0
                && String(modelData.problemId).toLowerCase()
                   === String(root.activeProblemId).toLowerCase()
                && String(modelData.oj).toLowerCase()
                   === String(root.activeOj).toLowerCase()
            readonly property bool solved: {
                root.solvedRevision
                return modelData.completed === true
                    || KideAccount.solvedProblems.isSolved(modelData.oj,
                                                           modelData.problemId)
            }

            Rectangle {
                visible: row.selected
                width: 2
                height: parent.height - 12
                radius: 1
                anchors.left: parent.left
                anchors.verticalCenter: parent.verticalCenter
                color: Theme.accent
            }

            MouseArea {
                id: rowMouse
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: Qt.PointingHandCursor
                onClicked: root.problemSelected(modelData.oj, modelData.problemId)
            }

            Text {
                id: idText
                x: 11
                width: 49
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.problemId
                color: row.selected ? Theme.accent : Theme.textMuted
                font.pixelSize: 11
                font.family: "Segoe UI"
                font.weight: Font.Medium
                elide: Text.ElideRight
            }

            Text {
                id: titleText
                x: 64
                width: parent.width - 70
                anchors.verticalCenter: parent.verticalCenter
                text: modelData.title || ""
                color: row.solved ? Theme.abyssTentacleRim
                                  : (row.selected ? Theme.textPrimary : Theme.textSecondary)
                font.pixelSize: 12
                font.family: "Microsoft YaHei UI"
                elide: Text.ElideRight
            }

            ToolTip {
                visible: rowMouse.containsMouse
                    && titleText.contentWidth > titleText.width
                text: modelData.title || ""
                delay: 350
            }
        }
    }

    AbstractButton {
        id: toggle
        z: 3
        width: 24
        height: 54
        anchors.right: parent.right
        anchors.rightMargin: 2
        anchors.verticalCenter: parent.verticalCenter
        hoverEnabled: true
        Accessible.role: Accessible.Button
        Accessible.name: root.expanded ? "收起题单栏" : "展开题单栏"

        background: Rectangle {
            radius: 7
            color: toggle.hovered
                ? Qt.rgba(110 / 255, 168 / 255, 254 / 255, 0.12)
                : Qt.rgba(21 / 255, 24 / 255, 30 / 255, 0.55)
            border.width: 1
            border.color: toggle.hovered
                ? Qt.rgba(110 / 255, 168 / 255, 254 / 255, 0.30)
                : Theme.border
        }

        contentItem: Text {
            text: root.expanded ? "‹" : "›"
            color: toggle.hovered ? Theme.textPrimary : Theme.textSecondary
            font.pixelSize: 24
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        onClicked: root.toggleRequested()
    }
}

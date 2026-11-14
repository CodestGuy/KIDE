import QtQuick
import QtQuick.Controls
import KIDE 1.0

// A deliberately small playlist rail.  It only mirrors an imported Pinnacle
// Road problem set; switching a row delegates the actual problem lifecycle to
// ProblemSheet.
Rectangle {
    id: root

    property var problems: []
    property bool expanded: true
    property string activeOj: ""
    property string activeProblemId: ""
    property real expandedWidth: 250
    readonly property real collapsedWidth: 24
    property real animatedWidth: expanded ? expandedWidth : collapsedWidth

    signal problemSelected(string oj, string problemId)
    signal toggleRequested()

    implicitWidth: animatedWidth
    color: Theme.chrome
    clip: true

    Behavior on animatedWidth {
        NumberAnimation { duration: Theme.durationNormal; easing.type: Easing.OutCubic }
    }

    Rectangle {
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        width: 1
        color: Theme.border
    }

    ListView {
        id: list
        visible: root.expanded
        anchors.left: parent.left
        anchors.leftMargin: 8
        anchors.top: parent.top
        anchors.topMargin: 8
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 8
        anchors.right: parent.right
        anchors.rightMargin: 18
        clip: true
        spacing: 2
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
            height: 38
            radius: Theme.radiusSmall
            color: row.selected
                ? Theme.selection
                : (rowMouse.containsMouse ? Theme.buttonHover : "transparent")

            readonly property bool selected: root.activeProblemId.length > 0
                && String(modelData.problemId).toLowerCase()
                   === String(root.activeProblemId).toLowerCase()
                && String(modelData.oj).toLowerCase()
                   === String(root.activeOj).toLowerCase()

            Rectangle {
                visible: row.selected
                width: 2
                height: parent.height - 10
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

            Row {
                anchors.left: parent.left
                anchors.leftMargin: 10
                anchors.right: parent.right
                anchors.rightMargin: 8
                anchors.verticalCenter: parent.verticalCenter
                spacing: 7

                Text {
                    width: 48
                    text: modelData.problemId
                    color: row.selected ? Theme.textPrimary : Theme.textSecondary
                    font.pixelSize: 11
                    font.family: "Segoe UI"
                    font.weight: row.selected ? Font.DemiBold : Font.Medium
                    elide: Text.ElideRight
                }

                Text {
                    id: titleText
                    width: parent.width - 55
                    text: modelData.title || ""
                    color: row.selected ? Theme.textPrimary : Theme.textSecondary
                    font.pixelSize: 11
                    font.family: "Microsoft YaHei UI"
                    elide: Text.ElideRight
                }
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
        width: 16
        height: 36
        anchors.right: parent.right
        anchors.rightMargin: 2
        anchors.verticalCenter: parent.verticalCenter
        hoverEnabled: true
        Accessible.role: Accessible.Button
        Accessible.name: root.expanded ? "收起题单栏" : "展开题单栏"

        background: Rectangle {
            radius: 4
            color: toggle.hovered ? Theme.buttonHover : "transparent"
        }

        contentItem: Text {
            text: root.expanded ? "‹" : "›"
            color: toggle.hovered ? Theme.textPrimary : Theme.textMuted
            font.pixelSize: 16
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        onClicked: root.toggleRequested()
    }
}

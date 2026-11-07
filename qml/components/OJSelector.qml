import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0
import ContestIDE.Backend 1.0

// Right-hand platform selector.  Only Luogu is registered in this build; the
// popup is intentionally a native QML surface so future providers can be added
// without changing the ProblemSheet contract.
Item {
    id: root

    implicitWidth: 176
    implicitHeight: 34

    AbstractButton {
        id: button
        width: 82
        height: 32
        anchors.left: parent.left
        anchors.verticalCenter: parent.verticalCenter
        text: OJ.platformName + " ▾"
        hoverEnabled: true

        background: Rectangle {
            radius: Theme.radiusSmall
            color: button.down ? Theme.buttonPressed
                               : (button.hovered ? Theme.buttonHover : "transparent")
            border.width: 1
            border.color: button.hovered ? Theme.borderStrong : Theme.border
        }

        contentItem: Text {
            text: button.text
            color: Theme.textPrimary
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }

        onClicked: {
            if (!OJ.ensureAccessChoice())
                return
            platformPopup.open()
        }
    }

    Text {
        anchors.left: button.right
        anchors.leftMargin: 8
        anchors.verticalCenter: parent.verticalCenter
        width: root.width - button.width - 8
        text: OJ.authStateText
        color: OJ.guest ? Theme.textMuted : Theme.textSecondary
        font.pixelSize: 11
        elide: Text.ElideRight
    }

    Popup {
        id: platformPopup
        parent: root
        x: Math.round(root.width - width)
        y: root.height + 6
        width: 224
        padding: 6
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusMedium
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: Column {
            spacing: 4

            Text {
                text: "在线评测平台"
                color: Theme.textMuted
                font.pixelSize: 10
                leftPadding: 8
                topPadding: 4
                bottomPadding: 2
            }

            Rectangle {
                width: parent.width
                height: 34
                radius: Theme.radiusSmall
                color: Theme.accentSoft

                RowLayout {
                    anchors.fill: parent
                    anchors.leftMargin: 10
                    anchors.rightMargin: 10
                    spacing: 8

                    Rectangle {
                        width: 5
                        height: 5
                        radius: 2.5
                        color: Theme.accent
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Text {
                        text: "洛谷"
                        color: Theme.textPrimary
                        font.pixelSize: 12
                        anchors.verticalCenter: parent.verticalCenter
                    }
                    Item { Layout.fillWidth: true }
                    Text {
                        text: "当前"
                        color: Theme.accent
                        font.pixelSize: 10
                        anchors.verticalCenter: parent.verticalCenter
                    }
                }

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: {
                        OJ.selectPlatform("luogu")
                        platformPopup.close()
                    }
                }
            }

        }
    }
}

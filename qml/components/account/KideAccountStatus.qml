import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Compact local KIDE account badge.  This is intentionally separate from the
// OJ platform selector and has no effect on OJ authentication.
Item {
    id: root

    visible: KideAccount.loggedIn
    implicitWidth: Math.min(180, 26 + nameText.implicitWidth + 18)
    implicitHeight: 30

    Rectangle {
        anchors.fill: parent
        radius: Theme.radiusSmall
        color: accountHover.hovered ? Theme.buttonHover : "transparent"
        border.width: accountHover.hovered ? 1 : 0
        border.color: Theme.border
    }

    Rectangle {
        id: avatar
        width: 22
        height: 22
        radius: 11
        anchors.left: parent.left
        anchors.leftMargin: 4
        anchors.verticalCenter: parent.verticalCenter
        color: Theme.accentSoft
        border.width: 1
        border.color: Theme.accent

        Text {
            anchors.centerIn: parent
            text: KideAccount.currentUser.length > 0
                  ? KideAccount.currentUser.charAt(0).toUpperCase() : "K"
            color: Theme.accent
            font.pixelSize: 11
            font.weight: Font.DemiBold
        }
    }

    Text {
        id: nameText
        anchors.left: avatar.right
        anchors.leftMargin: 6
        anchors.right: parent.right
        anchors.rightMargin: 6
        anchors.verticalCenter: parent.verticalCenter
        text: KideAccount.currentUser
        color: Theme.textSecondary
        font.pixelSize: 11
        elide: Text.ElideRight
        maximumLineCount: 1
    }

    HoverHandler {
        id: accountHover
        cursorShape: Qt.ArrowCursor
    }

    ToolTip.visible: accountHover.hovered
    ToolTip.text: KideAccount.currentUser
    Accessible.role: Accessible.StaticText
    Accessible.name: "KIDE 本地账号：" + KideAccount.currentUser
}

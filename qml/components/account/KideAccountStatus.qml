import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Compact KIDE account badge; independent from the OJ selector/session.
AbstractButton {
    id: root

    visible: KideAccount.loggedIn
    hoverEnabled: true

    signal kStarsRequested()
    implicitWidth: Math.min(190, 26 + nameText.implicitWidth + 18)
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
        cursorShape: Qt.PointingHandCursor
    }

    onClicked: accountMenu.popup()

    ToolTip.visible: accountHover.hovered && !accountMenu.visible
    ToolTip.text: KideAccount.currentUser

    Menu {
        id: accountMenu
        y: root.height + 4
        width: 240

        MenuItem {
            text: KideAccount.currentUser
            enabled: false
        }
        MenuItem {
            text: KideAccount.email.length > 0 ? KideAccount.email : "未设置邮箱"
            enabled: false
        }
        MenuItem {
            text: KideAccount.emailVerified ? "邮箱已验证" : "邮箱未验证"
            enabled: false
        }
        MenuSeparator {}
        MenuItem {
            text: "我的 K 星"
            enabled: !KideAccount.busy
            onTriggered: root.kStarsRequested()
        }
        MenuSeparator {}
        MenuItem {
            text: "退出登录"
            enabled: !KideAccount.busy
            onTriggered: KideAccount.logout()
        }
    }

    Accessible.name: "KIDE 账号：" + KideAccount.currentUser
}

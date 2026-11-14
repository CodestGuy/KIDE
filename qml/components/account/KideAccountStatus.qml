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
    signal pinnacleRoadRequested()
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

    onClicked: accountMenu.opened ? accountMenu.close() : accountMenu.open()

    ToolTip.visible: accountHover.hovered && !accountMenu.opened
    ToolTip.text: KideAccount.currentUser

    Popup {
        id: accountMenu
        parent: root
        popupType: Popup.Item
        x: root.width - width
        y: root.height + 4
        width: 184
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
            spacing: 2
            width: accountMenu.width - 12

            AbstractButton {
                width: parent.width
                height: 34
                enabled: !KideAccount.busy
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: "巅峰之路"
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: parent.hovered ? Theme.buttonHover : "transparent"
                }
                contentItem: Text {
                    text: "巅峰之路"
                    color: parent.enabled ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 12
                    leftPadding: 8
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    accountMenu.close()
                    root.pinnacleRoadRequested()
                }
            }

            AbstractButton {
                width: parent.width
                height: 34
                enabled: !KideAccount.busy
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: "我的K星"
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: parent.hovered ? Theme.buttonHover : "transparent"
                }
                contentItem: Text {
                    text: "我的K星"
                    color: parent.enabled ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 12
                    leftPadding: 8
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    accountMenu.close()
                    root.kStarsRequested()
                }
            }

            AbstractButton {
                width: parent.width
                height: 34
                enabled: !KideAccount.busy
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: "退出登录"
                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: parent.hovered ? Theme.buttonHover : "transparent"
                }
                contentItem: Text {
                    text: "退出登录"
                    color: parent.enabled ? Theme.textPrimary : Theme.textMuted
                    font.pixelSize: 12
                    leftPadding: 8
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    accountMenu.close()
                    KideAccount.logout()
                }
            }
        }
    }

    Accessible.name: "KIDE 账号：" + KideAccount.currentUser
}

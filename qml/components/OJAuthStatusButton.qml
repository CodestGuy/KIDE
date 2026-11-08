import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import QtQuick.Window
import KIDE 1.0
import KIDE.Backend 1.0

// Clickable per-platform authentication status.  The actual session operation
// is owned by OJManager; this component only exposes login/logout intent.
Item {
    id: root

    readonly property bool logoutMode: OJ.loggedIn || OJ.authStateName === "logoutFailed"
    readonly property color statusColor: {
        switch (OJ.authStateName) {
        case "loggedIn":
            return Theme.success
        case "sessionExpired":
            return Theme.warning
        case "loginFailed":
        case "logoutFailed":
            return Theme.error
        case "checking":
        case "loggingIn":
        case "loggingOut":
            return Theme.accent
        default:
            return Theme.textMuted
        }
    }
    readonly property color actionColor: logoutMode ? Theme.error : Theme.success
    // Perform the action only after the native popup has actually closed.
    // Popup.Window.close() is asynchronous; opening the official login dialog
    // from inside onClicked can otherwise be lost behind the closing popup.
    property string pendingAuthAction: ""

    function runPendingAuthAction() {
        const action = pendingAuthAction
        pendingAuthAction = ""
        if (action === "login") {
            OJ.beginLogin()
        } else if (action === "logout") {
            OJ.requestLogout()
        }
    }

    function closeMenu() {
        authMenu.close()
    }

    Timer {
        id: authActionFallbackTimer
        interval: 50
        repeat: false
        onTriggered: root.runPendingAuthAction()
    }

    implicitWidth: 104
    implicitHeight: 28
    width: 104
    height: 28

    AbstractButton {
        id: statusButton
        anchors.fill: parent
        enabled: !OJ.authBusy
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: "OJ 登录状态：" + OJ.authStateText
            + (OJ.authBusy ? "，操作进行中" : "，点击打开操作菜单")

        background: Rectangle {
            radius: Theme.radiusSmall
            color: statusButton.down ? Theme.buttonPressed
                   : (statusButton.hovered ? Theme.buttonHover : "transparent")
            border.width: 1
            border.color: statusButton.hovered ? Theme.borderStrong : "transparent"
        }

        contentItem: RowLayout {
            spacing: 5
            anchors.fill: parent
            anchors.leftMargin: 7
            anchors.rightMargin: 6

            Rectangle {
                width: 5
                height: 5
                radius: 2.5
                color: root.statusColor
                Layout.alignment: Qt.AlignVCenter
            }
            Text {
                text: OJ.authStateText
                color: OJ.authBusy ? Theme.textMuted : root.statusColor
                font.pixelSize: 11
                elide: Text.ElideRight
                verticalAlignment: Text.AlignVCenter
            }
            Text {
                text: "▾"
                color: statusButton.hovered ? Theme.textPrimary : Theme.textMuted
                font.pixelSize: 10
                Layout.alignment: Qt.AlignVCenter
            }
        }

        onClicked: authMenu.opened ? authMenu.close() : authMenu.open()
    }

    // A native popup window is used instead of a QML Item popup: the IDE hosts
    // native WebView2 child HWNDs, which are always above QML stacking.
    Popup {
        id: authMenu
        parent: root
        popupType: Popup.Window
        x: Math.round(root.width - width)
        y: root.height + 6
        width: 152
        padding: 8
        modal: false
        focus: true
        closePolicy: Popup.CloseOnEscape | Popup.CloseOnPressOutside
        onOpened: {
            // Popup.Window is a separate native window.  Activate it as soon
            // as it is shown so the very first click lands on the green button
            // rather than merely activating the popup window.
            Qt.callLater(function() {
                actionButton.forceActiveFocus()
                if (actionButton.Window.window)
                    actionButton.Window.window.requestActivate()
            })
        }
        onClosed: {
            root.runPendingAuthAction()
            statusButton.forceActiveFocus()
        }

        background: Rectangle {
            color: Theme.surface
            radius: Theme.radiusMedium
            border.width: 1
            border.color: Theme.borderStrong
        }

        contentItem: ColumnLayout {
            spacing: 7

            Text {
                Layout.fillWidth: true
                text: OJ.platformName + "账号"
                color: Theme.textMuted
                font.pixelSize: 10
                elide: Text.ElideRight
            }

            AbstractButton {
                id: actionButton
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                enabled: !OJ.authBusy
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: root.logoutMode ? "退出登录" : "进行登录"

                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: actionButton.enabled
                           ? (actionButton.down
                              ? Qt.darker(root.actionColor, 0.92)
                              : (actionButton.hovered
                                 ? Qt.lighter(root.actionColor, 1.10)
                                 : root.actionColor))
                           : Theme.borderStrong
                }

                contentItem: Text {
                    text: root.logoutMode ? "退出登录" : "进行登录"
                    color: "white"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }

                onClicked: {
                    root.pendingAuthAction = root.logoutMode ? "logout" : "login"
                    authMenu.close()
                    authActionFallbackTimer.restart()
                }
            }

            Text {
                Layout.fillWidth: true
                visible: OJ.authBusy
                text: OJ.authStateText
                color: Theme.textMuted
                font.pixelSize: 10
                horizontalAlignment: Text.AlignHCenter
            }
        }
    }

    Connections {
        target: OJ
        function onAuthChanged() { authMenu.close() }
        function onPlatformChanged() { authMenu.close() }
    }
}

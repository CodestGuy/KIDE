import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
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
    readonly property bool authMenuOpen: authMenu.opened

    signal syncKStarsRequested()
    property bool syncFlowLatch: false

    function closeMenu() {
        authMenu.close()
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

    // In-window popup: native Popup.Window can require an extra click to
    // activate, which made the green login action intermittently unresponsive.
    // Main.qml suspends the ProblemSheet WebView2 native child while this menu
    // is open, so the menu still cannot be covered by the browser HWND.
    Popup {
        id: authMenu
        parent: root
        popupType: Popup.Item
        x: Math.round(root.width - width)
        y: root.height + 6
        width: 184
        padding: 8
        modal: false
        focus: true
        // Keep this menu (and its sync button/spinner) open through the
        // logout/login/upload flow.  It may close normally when idle.
        closePolicy: (KStarSync.busy || root.syncFlowLatch)
                     ? Popup.CloseOnEscape
                     : (Popup.CloseOnEscape | Popup.CloseOnPressOutside)
        onOpened: actionButton.forceActiveFocus()
        onClosed: statusButton.forceActiveFocus()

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
                    authMenu.close()
                    if (root.logoutMode)
                        OJ.requestLogout()
                    else
                        OJ.beginLogin()
                }
            }

            AbstractButton {
                id: syncButton
                Layout.fillWidth: true
                Layout.preferredHeight: 36
                visible: OJ.loggedIn || KStarSync.busy || root.syncFlowLatch
                enabled: OJ.loggedIn && !OJ.authBusy && !KStarSync.busy
                hoverEnabled: true
                focusPolicy: Qt.StrongFocus
                Accessible.role: Accessible.Button
                Accessible.name: KStarSync.busy ? "正在同步K星" : "同步K星"

                background: Rectangle {
                    radius: Theme.radiusSmall
                    color: KStarSync.busy
                           ? Theme.surface
                           : (syncButton.enabled
                              ? (syncButton.down ? Qt.darker(Theme.accent, 0.92)
                                                 : (syncButton.hovered
                                                    ? Qt.lighter(Theme.accent, 1.10)
                                                    : Theme.accentSoft))
                              : Theme.border)
                    border.width: 1
                    border.color: (syncButton.enabled || KStarSync.busy)
                                  ? Theme.accent : Theme.borderStrong
                }

                contentItem: RowLayout {
                    spacing: 6
                    BusyIndicator {
                        Layout.preferredWidth: 18
                        Layout.preferredHeight: 18
                        running: KStarSync.busy
                        visible: running
                    }
                    Text {
                        Layout.fillWidth: true
                        text: KStarSync.busy ? "正在同步 K 星…" : "同步K星"
                        color: KStarSync.busy ? Theme.accent
                                              : (syncButton.enabled
                                                 ? Theme.textPrimary
                                                 : Theme.textMuted)
                        font.pixelSize: 12
                        font.weight: Font.DemiBold
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                }

                onClicked: {
                    // Do not close the menu: this is the persistent progress
                    // button for the whole logout/login/upload flow.
                    root.syncFlowLatch = true
                    root.syncKStarsRequested()
                }
            }

            Text {
                Layout.fillWidth: true
                visible: OJ.authBusy || (OJ.loggedIn && OJ.loggedInUid.length === 0)
                text: OJ.authBusy
                      ? OJ.authStateText
                      : "需要重新登录洛谷以确认 UID"
                color: Theme.textMuted
                font.pixelSize: 10
                horizontalAlignment: Text.AlignHCenter
                wrapMode: Text.WordWrap
            }
        }
    }

    Connections {
        target: OJ
        function onAuthChanged() {
            if (!KStarSync.busy && !root.syncFlowLatch)
                authMenu.close()
        }
        function onPlatformChanged() { authMenu.close() }
    }

    Connections {
        target: KStarSync
        function onFinished(message, error) {
            root.syncFlowLatch = false
            authMenu.close()
        }
    }
}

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
    }

    Row {
        anchors.right: parent.right
        anchors.rightMargin: Theme.spacingLg
        anchors.verticalCenter: parent.verticalCenter
        spacing: 8

        KideAccountStatus {
            anchors.verticalCenter: parent.verticalCenter
            onKStarsRequested: bar.kStarsRequested()
        }

        // Persistent K-star action.  Unlike the OJ menu item this button stays
        // in the top bar while waiting for Luogu login and while uploading, so
        // the spinner and progress remain visible.  While active it acts as a
        // cancel button.
        AbstractButton {
            id: syncKStarsButton
            readonly property bool syncing: KStarSync.busy
            readonly property bool authBusy: OJ.authBusy && !syncing
            readonly property bool active: syncing || authBusy
            width: 148
            height: 28
            visible: OJ.loggedIn || syncing || OJ.authBusy
            enabled: syncing || (OJ.loggedIn && !OJ.authBusy)
            hoverEnabled: true
            focusPolicy: Qt.StrongFocus
            Accessible.role: Accessible.Button
            Accessible.name: syncing ? "正在同步K星，点击取消"
                                     : (authBusy ? "正在重新登录洛谷" : "同步K星")
            onClicked: {
                if (syncing)
                    KStarSync.cancel()
                else if (!authBusy)
                    bar.kStarsSyncRequested()
            }

            background: Rectangle {
                radius: Theme.radiusSmall
                color: active ? Theme.surface
                              : (syncKStarsButton.hovered ? Theme.buttonHover
                                                          : "transparent")
                border.width: 1
                border.color: active ? Theme.accent
                                     : (syncKStarsButton.hovered
                                        ? Theme.borderStrong : Theme.border)
            }

            contentItem: RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 7
                anchors.rightMargin: 4
                spacing: 5

                BusyIndicator {
                    Layout.preferredWidth: 16
                    Layout.preferredHeight: 16
                    running: syncKStarsButton.active
                    visible: running
                }

                Text {
                    Layout.fillWidth: true
                    text: syncKStarsButton.syncing ? "正在同步K星…"
                          : (syncKStarsButton.authBusy ? "正在重新登录…"
                                                       : "同步K星")
                    color: syncKStarsButton.active ? Theme.accent : Theme.textPrimary
                    font.pixelSize: 11
                    elide: Text.ElideRight
                    verticalAlignment: Text.AlignVCenter
                }

                Text {
                    visible: syncKStarsButton.syncing
                    text: "×"
                    color: Theme.textMuted
                    font.pixelSize: 14
                    Layout.rightMargin: 2
                }
            }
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

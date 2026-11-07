import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0
import ContestIDE.Backend 1.0

Dialog {
    id: root

    signal browseRequested()
    signal loginRequested()

    modal: true
    focus: true
    closePolicy: Popup.CloseOnEscape
    width: 450
    padding: 24
    parent: Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.52)
    }

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLarge
        border.width: 1
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: 12

        RowLayout {
            spacing: 10
            Rectangle {
                width: 8
                height: 8
                radius: 4
                color: Theme.accent
            }
            Text {
                text: "欢迎使用洛谷"
                color: Theme.textPrimary
                font.pixelSize: 17
                font.weight: Font.DemiBold
            }
        }

        Text {
            Layout.fillWidth: true
            text: "登录后可以直接向洛谷提交代码，并查看自己的远程评测结果。未登录也可以阅读公开题面、编写代码并运行本地样例。"
            color: Theme.textSecondary
            font.pixelSize: 12
            wrapMode: Text.Wrap
            lineHeight: 1.35
        }

        Rectangle {
            Layout.fillWidth: true
            implicitHeight: webNote.implicitHeight + 18
            radius: Theme.radiusSmall
            color: Theme.background
            border.width: 1
            border.color: Theme.border

            Text {
                id: webNote
                anchors.fill: parent
                anchors.margins: 9
                text: "Qt 6.8.3 的官方 Qt WebEngine 仅提供 MSVC 构建，当前 MinGW 套件无法链接。本构建使用 Windows 官方 WebView2 内嵌真实洛谷页面：账号密码、验证码和提交都在官方网页中完成，IDE 不保存密码。"
                color: Theme.textMuted
                font.pixelSize: 10
                wrapMode: Text.Wrap
                lineHeight: 1.3
            }
        }

        RowLayout {
            Layout.fillWidth: true
            spacing: 8
            Item { Layout.fillWidth: true }

            ActionButton {
                text: "登录洛谷"
                Layout.preferredWidth: 108
                onClicked: {
                    root.close()
                    OJ.beginLogin()
                    root.loginRequested()
                }
            }

            ActionButton {
                text: "仅浏览题目"
                Layout.preferredWidth: 108
                emphasized: true
                onClicked: {
                    OJ.setGuestMode()
                    root.close()
                    root.browseRequested()
                }
            }
        }
    }
}

import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0

Dialog {
    id: root

    signal continueRequested()
    signal cancelRequested()

    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose
    width: 460
    padding: 22
    parent: Overlay.overlay
    x: parent ? Math.round((parent.width - width) / 2) : 0
    y: parent ? Math.round((parent.height - height) / 2) : 0

    Overlay.modal: Rectangle {
        color: Qt.rgba(0, 0, 0, 0.45)
    }

    background: Rectangle {
        color: Theme.surface
        radius: Theme.radiusLarge
        border.width: 1
        border.color: Theme.borderStrong
    }

    contentItem: ColumnLayout {
        spacing: 10

        Text {
            text: "当前有提交操作未完成"
            color: Theme.textPrimary
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            text: "当前洛谷平台存在尚未完成的提交或评测操作。退出登录可能中断页面上的操作，但不会删除已生成的提交记录。是否继续退出登录？"
            color: Theme.textSecondary
            font.pixelSize: 13
            wrapMode: Text.Wrap
            lineHeight: 1.25
        }
    }

    footer: RowLayout {
        spacing: 8

        Item { Layout.fillWidth: true }

        ActionButton {
            text: "取消"
            compact: true
            onClicked: {
                root.close()
                root.cancelRequested()
            }
        }

        ActionButton {
            text: "继续退出"
            compact: true
            danger: true
            onClicked: {
                root.close()
                root.continueRequested()
            }
        }
    }
}

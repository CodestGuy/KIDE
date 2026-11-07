import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0

Dialog {
    id: root

    property string actionLabel: "继续"

    signal saveRequested()
    signal discardRequested()
    signal cancelRequested()

    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose
    width: 440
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
            text: "未保存的修改"
            color: Theme.textPrimary
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        Text {
            text: "当前文档有未保存的修改，是否在“" + root.actionLabel + "”之前保存？"
            color: Theme.textSecondary
            font.pixelSize: 13
            wrapMode: Text.Wrap
            Layout.fillWidth: true
            lineHeight: 1.2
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
            text: "不保存"
            compact: true
            danger: true
            onClicked: {
                root.close()
                root.discardRequested()
            }
        }

        ActionButton {
            text: "保存"
            compact: true
            emphasized: true
            onClicked: {
                root.close()
                root.saveRequested()
            }
        }
    }
}

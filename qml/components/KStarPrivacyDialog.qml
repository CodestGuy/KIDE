import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0

// One-choice privacy reminder.  It is opened only after a background read of
// the user's own practice page reports privacy=true.  It intentionally has no
// secondary action: the user acknowledges and then changes the Luogu setting.
Dialog {
    id: root

    property string detail: ""

    modal: true
    focus: true
    closePolicy: Popup.NoAutoClose
    width: 430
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
            text: "同步 K 星"
            color: Theme.textPrimary
            font.pixelSize: 16
            font.weight: Font.DemiBold
        }

        Text {
            Layout.fillWidth: true
            text: "你的洛谷练习记录当前未公开，KIDE 无法读取已通过题目。"
            color: Theme.textPrimary
            font.pixelSize: 13
            wrapMode: Text.Wrap
            lineHeight: 1.2
        }

        Text {
            Layout.fillWidth: true
            text: "请打开洛谷个人主页 → 隐私设置，将“练习记录”设为公开，"
                  + "然后重新点击“同步K星”。\n\n"
                  + "同步完成后，你可以随时把练习记录重新关回隐私。"
            color: Theme.textSecondary
            font.pixelSize: 12
            wrapMode: Text.Wrap
            lineHeight: 1.22
        }
    }

    footer: RowLayout {
        spacing: 8
        Item { Layout.fillWidth: true }
        ActionButton {
            text: "我已知晓"
            emphasized: true
            onClicked: root.close()
        }
    }
}

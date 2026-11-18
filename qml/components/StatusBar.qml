import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

// Deep-sea status line: one quiet row of dim text, no slab and no hard border.
// Every item from the previous bar is kept: file name with modified mark, C++
// standard, compiler (still clickable to configure), cursor position, encoding.
Rectangle {
    id: root

    property int cursorLine: 1
    property int cursorColumn: 1

    implicitHeight: Theme.statusBarHeight
    color: Theme.panelBackground

    // Fading hairline instead of a solid top border.
    Rectangle {
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 1
        gradient: Gradient {
            orientation: Gradient.Horizontal
            GradientStop { position: 0.00; color: "transparent" }
            GradientStop { position: 0.20; color: Qt.rgba(0.43, 0.78, 0.86, 0.08) }
            GradientStop { position: 0.80; color: Qt.rgba(0.43, 0.78, 0.86, 0.08) }
            GradientStop { position: 1.00; color: "transparent" }
        }
    }

    component Dot: Text {
        text: "·"
        color: Qt.rgba(0.30, 0.40, 0.48, 0.6)
        font.pixelSize: 11
        Layout.alignment: Qt.AlignVCenter
    }

    RowLayout {
        anchors.fill: parent
        anchors.leftMargin: 24
        anchors.rightMargin: 24
        spacing: 9

        Rectangle {
            width: 4
            height: 4
            radius: 2
            color: App.compileFailed ? Theme.error
                 : (App.documentModified ? Theme.warning : Theme.abyssGlow)
            opacity: 0.85
            Layout.alignment: Qt.AlignVCenter
        }

        Text {
            text: App.documentFileName + (App.documentModified ? " *" : "")
            color: Theme.textMuted
            font.pixelSize: 11
            font.letterSpacing: 0.5
            elide: Text.ElideRight
            Layout.maximumWidth: 240
            Layout.alignment: Qt.AlignVCenter
        }

        Dot {}

        Text {
            text: App.cppStandard
            color: Theme.textMuted
            font.pixelSize: 11
            font.letterSpacing: 0.5
            Layout.alignment: Qt.AlignVCenter
        }

        Item { Layout.fillWidth: true }

        Item {
            Layout.preferredWidth: compilerLabel.implicitWidth
            Layout.preferredHeight: 18

            Text {
                id: compilerLabel
                anchors.fill: parent
                text: App.compilerStatusText
                color: !App.compilerAvailable ? Theme.error
                     : (compilerHover.hovered ? Theme.textSecondary : Theme.textMuted)
                font.pixelSize: 11
                font.letterSpacing: 0.5
                verticalAlignment: Text.AlignVCenter
                elide: Text.ElideRight
            }

            MouseArea {
                anchors.fill: parent
                cursorShape: Qt.PointingHandCursor
                onClicked: App.requestCompilerConfiguration()
            }

            HoverHandler {
                id: compilerHover
                cursorShape: Qt.PointingHandCursor
            }
        }

        Dot {}

        Text {
            text: "行 " + root.cursorLine + "，列 " + root.cursorColumn
            color: Theme.textMuted
            font.pixelSize: 11
            font.letterSpacing: 0.5
            Layout.alignment: Qt.AlignVCenter
        }

        Dot {}

        Text {
            text: "UTF-8"
            color: Theme.textMuted
            font.pixelSize: 11
            font.letterSpacing: 0.5
            Layout.alignment: Qt.AlignVCenter
        }
    }
}

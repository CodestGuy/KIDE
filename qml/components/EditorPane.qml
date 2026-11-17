import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

Rectangle {
    id: root
    color: Theme.editorBackground

    readonly property alias cursorLine: codeEditor.cursorLine
    readonly property alias cursorColumn: codeEditor.cursorColumn

    function replaceText(text) {
        codeEditor.replaceText(text)
    }

    function placeCursorInMainBody() {
        codeEditor.placeCursorInMainBody()
    }

    function forceEditorFocus() {
        codeEditor.forceEditorFocus()
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        Rectangle {
            Layout.fillWidth: true
            Layout.preferredHeight: Theme.editorHeaderHeight
            color: Theme.editorBackground

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: 14
                anchors.rightMargin: 14
                spacing: 8

                Rectangle {
                    width: 5
                    height: 5
                    radius: 2.5
                    color: App.documentModified ? Theme.warning : Theme.textMuted
                    Layout.alignment: Qt.AlignVCenter
                }

                Text {
                    text: App.documentFileName
                    color: Theme.textPrimary
                    font.pixelSize: 12
                    elide: Text.ElideRight
                    Layout.maximumWidth: 420
                    Layout.alignment: Qt.AlignVCenter
                }

                Text {
                    text: "未保存"
                    visible: App.documentModified
                    color: Theme.warning
                    font.pixelSize: 11
                    Layout.alignment: Qt.AlignVCenter
                }

                Item { Layout.fillWidth: true }

                Text {
                    text: App.cppStandard
                    color: Theme.textMuted
                    font.pixelSize: 11
                    Layout.alignment: Qt.AlignVCenter
                }
            }
        }

        CodeEditor {
            id: codeEditor
            Layout.fillWidth: true
            Layout.fillHeight: true
        }
    }

    // One-shot bioluminescent edge glow on a successful compile.  It overlays
    // the whole editor pane and is purely decorative.
    AbyssSuccessGlow {
        id: successGlow
        anchors.fill: parent
    }

    Connections {
        target: App
        function onCompileSuccessPulseChanged() {
            successGlow.pulse()
        }
    }
}

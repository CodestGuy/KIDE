import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

Rectangle {
    id: root
    color: Theme.editorBackground

    signal diagnosticsRequested()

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

    // The old in-window console and compile/run status text are intentionally
    // absent in the Abyss design.  This compact failure callout supplies the
    // information that must remain available: the first actionable diagnostic
    // and a way to open the complete compiler output on demand.
    Rectangle {
        id: failureBar
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.leftMargin: 14
        anchors.rightMargin: 14
        anchors.bottomMargin: 12
        height: 46
        radius: 7
        z: 70
        visible: App.compileFailed && !App.compileFailureDismissed
        color: Qt.rgba(0.015, 0.075, 0.095, 0.97)
        border.width: 1
        border.color: Qt.rgba(0.24, 0.94, 0.77, 0.42)

        RowLayout {
            anchors.fill: parent
            anchors.leftMargin: 12
            anchors.rightMargin: 8
            spacing: 10

            Rectangle {
                width: 5
                height: 5
                radius: 2.5
                color: Theme.abyssGlow
                Layout.alignment: Qt.AlignVCenter
            }

            Text {
                Layout.fillWidth: true
                Layout.alignment: Qt.AlignVCenter
                text: App.hasCompileError
                    ? "第 " + App.errorLine
                      + (App.errorColumn > 0 ? " 行，第 " + App.errorColumn + " 列" : " 行")
                      + "：" + App.errorMessage
                    : "编译失败，无法定位到源代码行。"
                color: Theme.textPrimary
                font.pixelSize: 12
                elide: Text.ElideRight
                Accessible.name: text
            }

            Text {
                text: "详情"
                color: Theme.abyssGlow
                font.pixelSize: 12
                Layout.alignment: Qt.AlignVCenter
                Accessible.name: "查看完整编译诊断"

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: root.diagnosticsRequested()
                }
            }

            Text {
                text: "×"
                color: Theme.textMuted
                font.pixelSize: 16
                Layout.alignment: Qt.AlignVCenter
                Accessible.name: "关闭编译错误提示"

                MouseArea {
                    anchors.fill: parent
                    cursorShape: Qt.PointingHandCursor
                    onClicked: App.dismissCompileError()
                }
            }
        }
    }
}

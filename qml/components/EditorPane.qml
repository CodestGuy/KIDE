import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

Rectangle {
    id: root
    // Painted by the ambience layers below so the seabed glow shows through.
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

    // Deep-sea ambience behind the code: a dim seabed glow at the lower right
    // and faint caustic light from the surface.  Purely decorative.
    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#070B12" }
            GradientStop { position: 1.0; color: Theme.editorBackground }
        }
    }

    Canvas {
        id: ambience
        anchors.fill: parent
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height
            if (w <= 0 || h <= 0)
                return

            const glow = ctx.createRadialGradient(w * 0.82, h * 1.06, 0,
                                                  w * 0.82, h * 1.06, Math.max(w, h) * 0.62)
            glow.addColorStop(0.0, "rgba(20,92,110,0.22)")
            glow.addColorStop(1.0, "rgba(20,92,110,0)")
            ctx.fillStyle = glow
            ctx.fillRect(0, 0, w, h)

            const caustics = [[0.22, 0.06], [0.56, 0.05], [0.84, 0.05]]
            for (let i = 0; i < caustics.length; ++i) {
                const cx = w * caustics[i][0]
                const g = ctx.createRadialGradient(cx, 0, 0, cx, 0, 300)
                g.addColorStop(0.0, "rgba(120,220,230," + caustics[i][1] + ")")
                g.addColorStop(1.0, "rgba(120,220,230,0)")
                ctx.fillStyle = g
                // Fill the whole surface so the radial gradient's transparent
                // edge is the only boundary; a short fillRect would leave a
                // visible horizontal seam at its bottom edge.
                ctx.fillRect(0, 0, w, h)
            }
        }
    }

    // Marine snow: a few still, dim specks in the open water to the right of
    // typical code width.  Deterministic so the field does not jump on resize.
    Canvas {
        id: marineSnow
        anchors.fill: parent
        opacity: 0.9
        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height
            if (w < 700 || h <= 0)
                return
            let seed = 4
            function rand() {
                seed = (seed * 16807) % 2147483647
                return seed / 2147483647
            }
            const left = Math.max(520, w * 0.34)
            for (let i = 0; i < 46; ++i) {
                const x = left + rand() * (w - left - 24)
                const y = 24 + rand() * (h - 72)
                const r = 0.6 + rand() * 1.1
                const a = 0.05 + rand() * 0.15
                ctx.beginPath()
                ctx.arc(x, y, r, 0, Math.PI * 2)
                ctx.fillStyle = "rgba(159,233,223," + a.toFixed(3) + ")"
                ctx.fill()
            }
        }
    }

    ColumnLayout {
        anchors.fill: parent
        spacing: 0

        // The file name, unsaved marker and C++ standard now live in the top
        // bar; a short spacer keeps the code from touching the tide line.
        Item {
            Layout.fillWidth: true
            Layout.preferredHeight: 10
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

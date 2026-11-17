import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.Widgets 1.0

// Editor surface: custom Flickable, painted line-number gutter and a plain
// TextArea.  The text property is never bound to C++; it is assigned only when
// AppController emits a whole-document replacement, and keystrokes are pushed
// to App.updateSource().
Item {
    id: root

    readonly property string text: codeArea.text
    readonly property var textDocument: codeArea.textDocument
    readonly property int cursorLine: lineNumber
    readonly property int cursorColumn: columnNumber

    // Abyss error marker: the compiler-reported first error line/column and
    // their position in root coordinates, for the error tentacle to point at.
    // -1 when there is no error or it is scrolled out of view.
    readonly property int errorLine: App.hasCompileError ? App.errorLine : 0
    readonly property int errorColumn: App.hasCompileError ? App.errorColumn : 0
    property real errorLineCenterY: -1
    property real errorTipX: -1
    property bool highlightReady: false

    function characterIndexForColumn(lineText, column) {
        // GCC's default diagnostic column unit is a 1-based display column.
        // Walk the line and expand tabs the same way a text display does, so
        // the marker lands on the character rather than on a tab byte.
        if (column <= 1)
            return 0
        let displayColumn = 1
        let index = 0
        while (index < lineText.length && displayColumn < column) {
            if (lineText.charAt(index) === "\t")
                displayColumn += 8 - ((displayColumn - 1) % 8)
            else
                ++displayColumn
            ++index
        }
        return index
    }

    function cursorRectForError(line, column) {
        if (line < 1)
            return null
        const lines = codeArea.text.split("\n")
        if (line > lines.length)
            return null
        let pos = 0
        for (let i = 0; i < line - 1; ++i)
            pos += lines[i].length + 1
        const lineText = lines[line - 1]
        pos += characterIndexForColumn(lineText, column)
        return codeArea.positionToRectangle(pos)
    }

    function updateErrorGeometry() {
        const line = root.errorLine
        if (line < 1) {
            errorHighlight.visible = false
            root.errorLineCenterY = -1
            root.errorTipX = -1
            return
        }
        const rect = cursorRectForError(line, root.errorColumn)
        if (!rect) {
            errorHighlight.visible = false
            root.errorLineCenterY = -1
            root.errorTipX = -1
            return
        }
        // Translate editor-text coordinates to root coordinates (through the
        // gutter offset and the flickable scroll).
        const topInFlick = rect.y - flick.contentY
        const leftInFlick = rect.x - flick.contentX
        errorHighlight.y = topInFlick
        errorHighlight.height = rect.height
        const inView = topInFlick + rect.height > 0 && topInFlick < flick.height
        errorHighlight.visible = root.highlightReady && inView
        root.errorLineCenterY = inView
            ? (topInFlick + rect.height / 2) : -1
        root.errorTipX = inView
            ? Math.max(flick.x,
                       Math.min(flick.x + flick.width,
                                flick.x + leftInFlick + rect.width / 2))
            : -1
    }

    function scheduleErrorHighlight() {
        // The error band must not slide from the previous line (or from line 1
        // on the first failure).  Keep it hidden while the tentacle reaches the
        // new error, then reveal it directly at the target line.
        root.highlightReady = false
        errorHighlight.visible = false
        if (App.hasCompileError)
            highlightRevealTimer.restart()
        else
            highlightRevealTimer.stop()
    }

    Timer {
        id: highlightRevealTimer
        interval: 600
        repeat: false
        onTriggered: {
            if (!App.hasCompileError)
                return
            root.highlightReady = true
            root.updateErrorGeometry()
        }
    }

    property int lineNumber: 1
    property int columnNumber: 1
    property real wheelZoomAccumulator: 0

    function handleEditorWheelZoom(event) {
        let delta = event.angleDelta.y
        if (delta === 0) {
            // Pixel deltas are used by high-resolution touchpads.  Convert
            // them to the same 120-unit step scale as a standard wheel.
            delta = event.pixelDelta.y * 3
        }
        if (delta === 0)
            return

        root.wheelZoomAccumulator += delta
        let steps = 0
        while (root.wheelZoomAccumulator >= 120) {
            root.wheelZoomAccumulator -= 120
            steps++
        }
        while (root.wheelZoomAccumulator <= -120) {
            root.wheelZoomAccumulator += 120
            steps--
        }
        if (steps === 0)
            return

        App.editorFontSize = Math.max(8, Math.min(36, App.editorFontSize + steps))
        Qt.callLater(root.ensureCursorVisible)
    }

    readonly property int lineDigits: Math.max(2, String(codeArea.lineCount).length)
    readonly property real gutterWidth: Math.max(48,
                                                 Math.ceil(metrics.averageCharacterWidth * lineDigits) + 24)

    function forceEditorFocus() {
        codeArea.forceActiveFocus()
    }

    function replaceText(newText) {
        // Whole-document replacement invalidates all auto-pair bookkeeping.
        SmartEdit.clearState()
        codeArea.text = newText
        codeArea.cursorPosition = 0
        flick.contentX = 0
        flick.contentY = 0
        updateCursorPosition()
    }

    function applySmartEditResult(result) {
        if (!result || !result.handled)
            return false
        if (result.selectionStart !== result.selectionEnd) {
            // Wrapping keeps the wrapped source selected for quick replacement.
            codeArea.select(result.selectionStart, result.selectionEnd)
        } else {
            codeArea.cursorPosition = result.cursorPosition
        }
        root.updateCursorPosition()
        Qt.callLater(root.ensureCursorVisible)
        return true
    }

    function placeCursorInMainBody() {
        const marker = "int main()"
        const markerIndex = codeArea.text.indexOf(marker)
        if (markerIndex >= 0) {
            const braceLineEnd = codeArea.text.indexOf("\n", markerIndex)
            if (braceLineEnd >= 0) {
                const lineEnd = codeArea.text.indexOf("\n", braceLineEnd + 1)
                const end = lineEnd < 0 ? codeArea.text.length : lineEnd
                const line = codeArea.text.substring(braceLineEnd + 1, end)
                let indent = 0
                while (indent < line.length
                       && (line.charAt(indent) === " " || line.charAt(indent) === "\t"))
                    ++indent
                codeArea.cursorPosition = braceLineEnd + 1 + indent
                if (indent > 0)
                    SmartEdit.trackIndent(braceLineEnd + 1, line.substring(0, indent))
                return
            }
        }
        codeArea.cursorPosition = 0
    }

    function updateCursorPosition() {
        const prefix = codeArea.text.substring(0, codeArea.cursorPosition)
        const lines = prefix.split("\n")
        root.lineNumber = lines.length
        root.columnNumber = lines[lines.length - 1].length + 1
    }

    function ensureCursorVisible() {
        if (!codeArea.activeFocus)
            return
        const rect = codeArea.positionToRectangle(codeArea.cursorPosition)
        const margin = 12
        if (rect.y < flick.contentY + margin) {
            flick.contentY = Math.max(0, rect.y - margin)
        } else if (rect.y + rect.height > flick.contentY + flick.height - margin) {
            flick.contentY = Math.min(Math.max(0, flick.contentHeight - flick.height),
                                      rect.y + rect.height + margin - flick.height)
        }
        if (rect.x < flick.contentX + margin) {
            flick.contentX = Math.max(0, rect.x - margin)
        } else if (rect.x + 2 > flick.contentX + flick.width - margin) {
            flick.contentX = Math.min(Math.max(0, flick.contentWidth - flick.width),
                                      rect.x + 48 - flick.width)
        }
    }

    FontMetrics {
        id: metrics
        font: codeArea.font
    }

    Connections {
        target: App
        function onEditorFontSizeChanged() {
            Qt.callLater(root.ensureCursorVisible)
            Qt.callLater(root.updateErrorGeometry)
        }
        function onCompileErrorChanged() {
            root.scheduleErrorHighlight()
            Qt.callLater(root.updateErrorGeometry)
        }
    }

    onErrorLineChanged: {
        root.scheduleErrorHighlight()
        Qt.callLater(root.updateErrorGeometry)
    }

    Shortcut {
        sequence: "Ctrl+0"
        onActivated: App.editorFontSize = 15
    }

    // Gutter: no hard divider; a shadow that fades into the open water.
    Item {
        id: gutter
        width: root.gutterWidth
        height: root.height

        Rectangle {
            anchors.fill: parent
            anchors.rightMargin: -16
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.0; color: Qt.rgba(0.008, 0.02, 0.035, 0.55) }
                GradientStop { position: 1.0; color: "transparent" }
            }
        }

        LineNumberGutter {
            anchors.fill: parent
            textDocument: codeArea.textDocument
            scrollY: flick.contentY
            topPadding: codeArea.topPadding
            textColor: Theme.abyssLineNumber
            currentLine: root.cursorLine
            currentLineColor: Theme.abyssLineNumberActive
        }
    }

    // Faint horizontal light band on the cursor line, fading to the right and
    // softly into the neighbouring lines.  The vertical fade avoids a hard
    // one-pixel colour step at the top/bottom of the old rectangle.
    // Hidden while the error band is shown so the two never stack.
    ShaderEffect {
        id: currentLineBand
        x: 0
        width: root.width
        z: 1
        visible: codeArea.activeFocus && !errorHighlight.visible
        property rect cursorRect: codeArea.positionToRectangle(codeArea.cursorPosition)
        y: cursorRect.y - flick.contentY - 4
        height: cursorRect.height + 8
        property color bandColor: Qt.rgba(0.31, 0.85, 1.0, 0.05)
        fragmentShader: "
            varying highp vec2 qt_TexCoord0;
            uniform lowp vec4 bandColor;
            void main() {
                float vertical = smoothstep(0.0, 0.18, qt_TexCoord0.y)
                               * (1.0 - smoothstep(0.82, 1.0, qt_TexCoord0.y));
                float horizontal = 1.0 - smoothstep(0.0, 0.78, qt_TexCoord0.x);
                gl_FragColor = vec4(bandColor.rgb, bandColor.a * vertical * horizontal);
            }"
    }

    Flickable {
        id: flick
        anchors.left: gutter.right
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.bottom: parent.bottom
        clip: true
        boundsBehavior: Flickable.StopAtBounds
        flickableDirection: Flickable.HorizontalAndVerticalFlick
        contentWidth: codeArea.width
        contentHeight: codeArea.height

        TextArea {
            id: codeArea
            x: 0
            y: 0
            width: Math.max(flick.width, implicitWidth)
            height: Math.max(flick.height, implicitHeight)

            textFormat: TextEdit.PlainText
            wrapMode: TextEdit.NoWrap
            selectByMouse: true
            persistentSelection: true
            activeFocusOnPress: true
            focus: true

            color: Theme.textPrimary
            selectionColor: Theme.selection
            selectedTextColor: Theme.textPrimary
            background: null

            // Same thin bar caret as before, tinted pale teal with a soft glow.
            cursorDelegate: Rectangle {
                id: caret
                width: 2
                color: "#BFF7EE"
                visible: codeArea.activeFocus && codeArea.selectionStart === codeArea.selectionEnd
                opacity: blink.on ? 1 : 0

                Rectangle {
                    anchors.centerIn: parent
                    width: parent.width + 6
                    height: parent.height
                    radius: 3
                    color: Qt.rgba(0.24, 0.94, 0.77, 0.16)
                }

                Timer {
                    id: blink
                    property bool on: true
                    interval: 530
                    repeat: true
                    running: caret.visible
                    onRunningChanged: on = true
                    onTriggered: on = !on
                }

                Connections {
                    target: codeArea
                    function onCursorPositionChanged() { blink.on = true; blink.restart() }
                }
            }

            font.family: App.monoFontFamily
            font.pixelSize: App.editorFontSize
            tabStopDistance: 4 * metrics.averageCharacterWidth

            leftPadding: 14
            rightPadding: 28
            topPadding: 12
            bottomPadding: 16

            onTextChanged: {
                App.updateSource(text)
                Qt.callLater(root.updateCursorPosition)
                Qt.callLater(root.updateErrorGeometry)
            }
            onCursorPositionChanged: {
                root.updateCursorPosition()
                Qt.callLater(root.ensureCursorVisible)
            }

            Keys.onPressed: (event) => {
                if (event.key === Qt.Key_Tab && event.modifiers === Qt.NoModifier) {
                    const result = SmartEdit.handleTab(codeArea.cursorPosition,
                        codeArea.selectionStart, codeArea.selectionEnd)
                    if (root.applySmartEditResult(result))
                        event.accepted = true
                    return
                }

                // Never intercept IME composition, Ctrl/Alt/Meta shortcuts, or
                // paste/undo/redo.  Those must keep their native behaviour.
                if (event.modifiers & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier))
                    return
                if (codeArea.inputMethodComposing)
                    return

                if (event.text.length === 1) {
                    const result = SmartEdit.handleTextInput(event.text,
                        codeArea.cursorPosition, codeArea.selectionStart,
                        codeArea.selectionEnd)
                    if (root.applySmartEditResult(result)) {
                        event.accepted = true
                        return
                    }
                }

                const plainModifiers = (event.modifiers
                    & (Qt.ControlModifier | Qt.AltModifier | Qt.MetaModifier
                       | Qt.ShiftModifier)) === 0

                if (plainModifiers && event.key === Qt.Key_Backspace) {
                    const result = SmartEdit.handleBackspace(codeArea.cursorPosition,
                        codeArea.selectionStart, codeArea.selectionEnd)
                    if (root.applySmartEditResult(result)) {
                        event.accepted = true
                        return
                    }
                }

                if (plainModifiers
                    && (event.key === Qt.Key_Return || event.key === Qt.Key_Enter)) {
                    const result = SmartEdit.handleEnter(codeArea.cursorPosition,
                        codeArea.selectionStart, codeArea.selectionEnd)
                    if (root.applySmartEditResult(result)) {
                        event.accepted = true
                        return
                    }
                }
            }

            WheelHandler {
                target: null
                acceptedModifiers: Qt.ControlModifier
                acceptedDevices: PointerDevice.Mouse | PointerDevice.TouchPad
                blocking: true
                onWheel: function(event) {
                    root.handleEditorWheelZoom(event)
                    event.accepted = true
                }
            }
        }

        ScrollBar.vertical: ThinScrollBar {}
        ScrollBar.horizontal: ThinScrollBar {}

        onContentYChanged: root.updateErrorGeometry()
        onContentHeightChanged: Qt.callLater(root.updateErrorGeometry)

        Component.onCompleted: {
            App.attachEditor(codeArea.textDocument)
            SmartEdit.attach(codeArea.textDocument)
            SmartEdit.clearState()
            codeArea.text = App.sourceText
            root.updateCursorPosition()
            Qt.callLater(function() {
                root.forceEditorFocus()
                root.placeCursorInMainBody()
                root.updateCursorPosition()
            })
        }

        Component.onDestruction: SmartEdit.detach()
    }

    // Deep-sea highlight band over the first compiler-error line.  Lives in the
    // flick viewport (its y is already viewport-relative via updateErrorGeometry).
    Item {
        id: errorHighlight
        visible: false
        x: flick.x
        width: flick.width
        y: 0
        height: 0
        z: 5

        Rectangle {
            anchors.fill: parent
            gradient: Gradient {
                orientation: Gradient.Horizontal
                GradientStop { position: 0.00; color: Qt.rgba(0.24, 0.94, 0.77, 0.02) }
                GradientStop { position: 0.42; color: Qt.rgba(0.24, 0.94, 0.77, 0.12) }
                GradientStop { position: 0.70; color: Qt.rgba(0.31, 0.85, 1.00, 0.14) }
                GradientStop { position: 1.00; color: Qt.rgba(0.24, 0.94, 0.77, 0.05) }
            }
        }
        // Left bioluminescent edge bar.
        Rectangle {
            width: 3
            height: parent.height
            color: Theme.abyssGlow
            opacity: 0.9
            layer.enabled: true
        }
    }

    // The error tentacle reaches in from the right edge and points at the band.
    AbyssErrorTentacle {
        id: tentacle
        anchors.fill: parent
        z: 6
        shown: App.hasCompileError && root.errorLineCenterY >= 0
        targetY: root.errorLineCenterY >= 0 ? root.errorLineCenterY : height / 2
        targetX: root.errorTipX >= 0 ? root.errorTipX : width * 0.44
        onDismissRequested: App.dismissCompileError()
    }
}

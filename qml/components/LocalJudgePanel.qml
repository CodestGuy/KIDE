import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0

// Right-hand sample rail of the ProblemSheet.  Dragging its left edge
// collapses it to a slim strip or restores it up to the ordinary width
// supplied by ProblemSheet; double-clicking the edge toggles.
Rectangle {
    id: root

    gradient: Gradient {
        GradientStop { position: 0.0; color: Qt.rgba(0.043, 0.075, 0.114, 0.60) }
        GradientStop { position: 1.0; color: Qt.rgba(0.031, 0.055, 0.086, 0.40) }
    }
    clip: true

    signal runAllRequested()

    property real collapsedWidth: 52
    property real maxPanelWidth: 512
    property real panelWidth: maxPanelWidth
    readonly property real expandedFraction: Math.max(0, Math.min(1,
        (width - collapsedWidth) / Math.max(1, Math.min(160, maxPanelWidth - collapsedWidth))))
    property bool dragging: false
    property bool dragHovered: false
    property real dragStartWidth: 0
    property real dragStartPointerX: 0
    property var dragSamples: []
    property real snapDuration: 210
    property string customInputText: ""

    function runCustomTest() {
        if (LocalJudge.running || !OJ.hasProblem)
            return
        const timeout = OJ.timeLimitMs > 0
            ? Math.max(2000, OJ.timeLimitMs * 2) : 10000
        const samples = OJ.samples.slice()
        samples.push({
            input: root.customInputText,
            expectedOutput: "",
            custom: true
        })
        LocalJudge.runAll(App.currentSource(), samples, App.currentFilePath,
                          App.compilerPath, timeout)
    }

    Behavior on panelWidth {
        enabled: !root.dragging
        NumberAnimation {
            duration: root.snapDuration
            easing.type: Easing.OutCubic
        }
    }

    function localPointerX(mouseArea, mouse) {
        return mouseArea.mapToItem(root.parent, mouse.x, mouse.y).x
    }

    function clampWidth(value) {
        return Math.max(collapsedWidth, Math.min(maxPanelWidth, value))
    }

    function beginLocalDrag(mouseArea, mouse) {
        dragging = true
        panelWidth = clampWidth(width)
        dragStartWidth = panelWidth
        dragStartPointerX = localPointerX(mouseArea, mouse)
        dragSamples = [{ t: Date.now(), x: dragStartPointerX }]
    }

    function sampleLocalDrag(x) {
        const now = Date.now()
        const samples = dragSamples.slice()
        samples.push({ t: now, x: x })
        while (samples.length > 2 && now - samples[0].t > 120)
            samples.shift()
        dragSamples = samples
    }

    function endLocalDrag(pointerX) {
        if (!dragging)
            return
        sampleLocalDrag(pointerX)
        const now = Date.now()
        const samples = dragSamples.filter(function(s) {
            return now - s.t <= 120
        })
        let velocity = 0
        if (samples.length >= 2) {
            const first = samples[0]
            const last = samples[samples.length - 1]
            const dt = (last.t - first.t) / 1000
            if (dt > 0.008 && now - last.t < 90)
                velocity = (last.x - first.x) / dt
        }

        const moved = Math.abs(pointerX - dragStartPointerX)
        let target = clampWidth(panelWidth)
        if (moved >= 20 && Math.abs(velocity) >= 850) {
            // A fling to the right collapses; to the left restores.
            target = velocity > 0 ? collapsedWidth : maxPanelWidth
        } else if (panelWidth < collapsedWidth + 30) {
            target = collapsedWidth
        } else if (panelWidth > maxPanelWidth - 30) {
            target = maxPanelWidth
        }

        dragSamples = []
        dragging = false
        snapDuration = Math.min(260, Math.max(170, 170 + Math.abs(velocity) / 35))
        panelWidth = target
    }

    function statusLabel(key) {
        switch (key) {
        case "Passed": return "通过"
        case "WrongAnswer": return "答案错误"
        case "TimeLimitExceeded": return "超时"
        case "RuntimeError": return "运行错误"
        case "CompileError": return "编译失败"
        case "Ran": return "已运行"
        default: return "未测试"
        }
    }

    function statusColor(key) {
        switch (key) {
        case "Passed": return Theme.success
        case "WrongAnswer":
        case "RuntimeError":
        case "CompileError": return Theme.error
        case "TimeLimitExceeded": return Theme.warning
        case "Ran": return Theme.accent
        default: return Theme.textMuted
        }
    }

    // Read-only monospace sample text in a dark well.  Grows with its text up
    // to maxTextHeight, then scrolls.
    component SampleWell: Rectangle {
        id: well
        property string text
        property string placeholder
        property color textColor: Theme.textPrimary
        property real maxTextHeight: 96

        Layout.fillWidth: true
        implicitHeight: Math.min(maxTextHeight, wellText.implicitHeight) + 14
        radius: 8
        color: "#050A10"
        border.width: 1
        border.color: Qt.rgba(0.47, 0.71, 0.78, 0.08)
        clip: true

        ScrollView {
            id: wellScroll
            anchors.fill: parent
            anchors.leftMargin: 10
            anchors.rightMargin: 4
            anchors.topMargin: 7
            anchors.bottomMargin: 7
            clip: true
            background: null
            ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
            // Replacing a ScrollView's bar also replaces the style's geometry
            // bindings; without them the bar sits at the top-left corner.
            ScrollBar.vertical: ThinScrollBar {
                parent: wellScroll
                x: wellScroll.width - width
                y: wellScroll.topPadding
                height: wellScroll.availableHeight
                policy: ScrollBar.AsNeeded
                visible: size < 0.999
            }

            TextArea {
                id: wellText
                width: wellScroll.availableWidth
                text: well.text
                placeholderText: well.placeholder
                placeholderTextColor: Theme.textMuted
                readOnly: true
                selectByMouse: true
                wrapMode: TextEdit.Wrap
                color: well.textColor
                font.family: App.monoFontFamily
                font.pixelSize: 14
                padding: 0
                background: null
            }
        }
    }

    component StatusChip: Rectangle {
        id: chip
        property string label
        property color tone: Theme.textMuted
        implicitWidth: chipText.implicitWidth + 16
        implicitHeight: 18
        radius: 9
        color: Qt.rgba(tone.r, tone.g, tone.b, 0.09)

        Text {
            id: chipText
            anchors.centerIn: parent
            text: chip.label
            color: chip.tone
            font.pixelSize: 11
        }
    }

    component FieldLabel: Text {
        color: Theme.textMuted
        font.pixelSize: 11
        font.letterSpacing: 1
        Layout.topMargin: 8
        Layout.bottomMargin: 4
    }

    component CopyButton: AbstractButton {
        id: copyButton
        implicitWidth: copyText.implicitWidth
        implicitHeight: 22
        contentItem: Text {
            id: copyText
            text: copyButton.text
            color: copyButton.hovered ? Theme.abyssGlow : "#6F8799"
            font.pixelSize: 12
            verticalAlignment: Text.AlignVCenter
        }
        background: null
        HoverHandler { cursorShape: Qt.PointingHandCursor }
    }

    // Hairline divider along the rail's left edge.
    Rectangle {
        x: 0
        width: 1
        height: parent.height
        gradient: Gradient {
            GradientStop { position: 0.0; color: "transparent" }
            GradientStop { position: 0.2; color: Qt.rgba(0.43, 0.78, 0.86, 0.16) }
            GradientStop { position: 0.8; color: Qt.rgba(0.43, 0.78, 0.86, 0.16) }
            GradientStop { position: 1.0; color: "transparent" }
        }
    }

    // Drag the left edge right to collapse, or left to restore the original
    // (non-dragged) width.  It is deliberately independent from the
    // ProblemSheet drag handle.
    MouseArea {
        id: localDragArea
        x: 0
        width: 10
        height: parent.height
        z: 10
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.SizeHorCursor

        onHoveredChanged: root.dragHovered = containsMouse
        onPressed: function(mouse) {
            root.beginLocalDrag(localDragArea, mouse)
        }
        onPositionChanged: function(mouse) {
            if (!root.dragging)
                return
            const x = root.localPointerX(localDragArea, mouse)
            root.panelWidth = root.clampWidth(
                root.dragStartWidth - (x - root.dragStartPointerX))
            root.sampleLocalDrag(x)
        }
        onReleased: function(mouse) {
            root.endLocalDrag(root.localPointerX(localDragArea, mouse))
        }
        onCanceled: {
            root.dragging = false
            root.panelWidth = root.clampWidth(root.panelWidth)
        }
        onDoubleClicked: {
            root.panelWidth = root.panelWidth <= root.collapsedWidth + 1
                ? root.maxPanelWidth : root.collapsedWidth
        }

        ToolTip.visible: containsMouse
        ToolTip.delay: 450
        ToolTip.text: "拖动调整本地样例宽度，双击收起/展开"
    }

    Rectangle {
        id: localDragIndicator
        x: 2
        width: 4
        height: 42
        radius: 2
        anchors.verticalCenter: parent.verticalCenter
        z: 9
        color: root.dragHovered || root.dragging
               ? Theme.abyssGlow : Qt.rgba(0.47, 0.71, 0.78, 0.28)
        opacity: root.dragHovered || root.dragging ? 1 : 0.85
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        Behavior on opacity { NumberAnimation { duration: Theme.durationFast } }
    }

    // Collapsed strip: the run action and the rail's name stay reachable.
    Item {
        anchors.fill: parent
        opacity: 1 - root.expandedFraction
        visible: opacity > 0.01

        ActionButton {
            id: collapsedRun
            x: (parent.width - width) / 2 + 3
            y: 14
            pill: true
            primary: true
            text: "▸"
            textPixelSize: 15
            implicitWidth: 30
            implicitHeight: 30
            enabled: OJ.hasProblem && OJ.samples.length > 0
                     && !LocalJudge.running && !OJ.loading
            onClicked: root.runAllRequested()
            Accessible.name: LocalJudge.running ? "测试中…" : "运行全部样例"
            ToolTip.visible: hovered
            ToolTip.delay: 450
            ToolTip.text: LocalJudge.running ? "测试中…" : "运行全部样例"
        }

        Text {
            x: (parent.width - width) / 2 + 3
            anchors.top: collapsedRun.bottom
            anchors.topMargin: 16 + (implicitWidth - implicitHeight) / 2
            rotation: 90
            text: "本地样例" + (OJ.samples.length > 0 ? " · " + OJ.samples.length + " 组" : "")
            color: Theme.textSecondary
            font.pixelSize: 12
            font.letterSpacing: 1
        }
    }

    // Expanded rail.  Its width never shrinks below a readable minimum; the
    // rail clips it while collapsing instead of reflowing.
    ColumnLayout {
        x: 20
        y: 16
        width: Math.max(320, root.width - 38)
        height: root.height - 16
        spacing: 0
        opacity: root.expandedFraction
        visible: opacity > 0.01

        RowLayout {
            Layout.fillWidth: true
            Layout.preferredHeight: 32
            spacing: 8

            Text {
                text: "本地样例"
                color: Theme.textPrimary
                font.pixelSize: 15
                font.weight: Font.DemiBold
            }
            Text {
                text: OJ.samples.length > 0 ? (OJ.samples.length + " 组") : ""
                color: Theme.textMuted
                font.pixelSize: 12
            }
            Item { Layout.fillWidth: true }

            ActionButton {
                pill: true
                primary: true
                text: LocalJudge.running ? "测试中…" : "运行全部样例"
                implicitHeight: 32
                textPixelSize: 13
                enabled: OJ.hasProblem && OJ.samples.length > 0
                         && !LocalJudge.running && !OJ.loading
                onClicked: root.runAllRequested()
            }
        }

        Text {
            Layout.fillWidth: true
            Layout.topMargin: 6
            text: LocalJudge.status
            color: LocalJudge.running ? Theme.accent : Theme.textSecondary
            font.pixelSize: 12
            elide: Text.ElideRight
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            Layout.topMargin: 12
            clip: true
            spacing: 12
            model: OJ.samples
            visible: OJ.hasProblem
            boundsBehavior: Flickable.StopAtBounds
            ScrollBar.vertical: ThinScrollBar {}

            delegate: Rectangle {
                id: delegateRoot
                width: list.width - 6
                height: columns.implicitHeight + 24
                radius: 12
                color: Qt.rgba(0.035, 0.063, 0.102, 0.88)
                border.width: 1
                border.color: Qt.rgba(0.47, 0.71, 0.78, 0.10)

                property var result: LocalJudge.results.length > index
                                      ? LocalJudge.results[index] : ({})
                readonly property bool judged: result.status !== undefined
                readonly property color tone: root.statusColor(result.status)

                // Status edge: a short glowing filament on the left.
                Rectangle {
                    x: -2
                    y: 12
                    width: 6
                    height: parent.height - 24
                    radius: 3
                    visible: delegateRoot.judged
                    color: Qt.rgba(delegateRoot.tone.r, delegateRoot.tone.g,
                                   delegateRoot.tone.b, 0.16)
                }
                Rectangle {
                    x: 0
                    y: 14
                    width: 2
                    height: parent.height - 28
                    radius: 1
                    visible: delegateRoot.judged
                    color: delegateRoot.tone
                }

                TextEdit {
                    id: copyInput
                    visible: false
                    text: modelData.input
                }
                TextEdit {
                    id: copyOutput
                    visible: false
                    text: modelData.expectedOutput
                }

                ColumnLayout {
                    id: columns
                    x: 16
                    y: 11
                    width: parent.width - 30
                    spacing: 0

                    RowLayout {
                        Layout.fillWidth: true
                        Layout.preferredHeight: 22
                        spacing: 8

                        Text {
                            text: "样例 " + (index + 1)
                            color: Theme.textPrimary
                            font.pixelSize: 14
                            font.weight: Font.DemiBold
                        }
                        StatusChip {
                            label: root.statusLabel(delegateRoot.result.status)
                            tone: delegateRoot.tone
                        }
                        Text {
                            visible: delegateRoot.result.timeMs !== undefined
                            text: delegateRoot.result.timeMs !== undefined
                                  ? (delegateRoot.result.timeMs + " ms") : ""
                            color: Theme.textMuted
                            font.family: App.monoFontFamily
                            font.pixelSize: 12
                        }
                        Item { Layout.fillWidth: true }

                        CopyButton {
                            text: "复制输入"
                            onClicked: {
                                copyInput.selectAll()
                                copyInput.copy()
                            }
                        }
                        CopyButton {
                            text: "复制输出"
                            Layout.leftMargin: 4
                            onClicked: {
                                copyOutput.selectAll()
                                copyOutput.copy()
                            }
                        }
                    }

                    FieldLabel { text: "样例输入" }
                    SampleWell {
                        text: modelData.input.length > 0 ? modelData.input : "（空）"
                        maxTextHeight: 112
                    }

                    // Expected output and the actual program output obtained
                    // by the local judge, side by side.
                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            FieldLabel { text: "样例输出" }
                            SampleWell {
                                text: modelData.expectedOutput.length > 0
                                      ? modelData.expectedOutput : "（空）"
                                maxTextHeight: 96
                            }
                        }

                        ColumnLayout {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 1
                            Layout.alignment: Qt.AlignTop
                            spacing: 0

                            FieldLabel { text: "实际运行输出" }
                            SampleWell {
                                visible: delegateRoot.judged
                                text: delegateRoot.result.actualOutput !== undefined
                                      && delegateRoot.result.actualOutput.length > 0
                                      ? delegateRoot.result.actualOutput : "（空）"
                                textColor: delegateRoot.tone
                                border.color: delegateRoot.result.status === "Passed"
                                              ? Qt.rgba(0.47, 0.71, 0.78, 0.08)
                                              : Qt.rgba(delegateRoot.tone.r, delegateRoot.tone.g,
                                                        delegateRoot.tone.b, 0.18)
                                maxTextHeight: 90
                            }
                            Text {
                                Layout.fillWidth: true
                                visible: !delegateRoot.judged
                                text: "运行样例后在这里显示程序的实际输出。"
                                color: Theme.textMuted
                                font.pixelSize: 12
                                wrapMode: Text.Wrap
                            }
                        }
                    }
                }
            }

            footer: Item {
                width: list.width - 6
                height: customCard.height + (OJ.samples.length > 0 ? list.spacing : 0)

                Rectangle {
                    id: customCard
                    y: parent.height - height
                    width: parent.width
                    height: customColumns.implicitHeight + 24
                    radius: 12
                    color: Qt.rgba(0.035, 0.063, 0.102, 0.60)

                    property var customResult: LocalJudge.results.length > OJ.samples.length
                                                ? LocalJudge.results[OJ.samples.length] : ({})

                    // Dashed outline marks the one editable, user-defined case.
                    Canvas {
                        anchors.fill: parent
                        onWidthChanged: requestPaint()
                        onHeightChanged: requestPaint()
                        onPaint: {
                            const ctx = getContext("2d")
                            ctx.reset()
                            if (width <= 1 || height <= 1)
                                return
                            ctx.strokeStyle = "rgba(120,180,200,0.20)"
                            ctx.lineWidth = 1
                            ctx.setLineDash([4, 4])
                            ctx.beginPath()
                            ctx.roundedRect(0.5, 0.5, width - 1, height - 1, 12, 12)
                            ctx.stroke()
                        }
                    }

                    ColumnLayout {
                        id: customColumns
                        x: 16
                        y: 11
                        width: parent.width - 30
                        spacing: 0

                        RowLayout {
                            Layout.fillWidth: true
                            Layout.preferredHeight: 24
                            spacing: 8

                            Text {
                                text: "自定义测试"
                                color: Theme.textPrimary
                                font.pixelSize: 14
                                font.weight: Font.DemiBold
                            }
                            StatusChip {
                                label: root.statusLabel(customCard.customResult.status)
                                tone: root.statusColor(customCard.customResult.status)
                            }
                            Text {
                                visible: customCard.customResult.timeMs !== undefined
                                text: customCard.customResult.timeMs !== undefined
                                      ? (customCard.customResult.timeMs + " ms") : ""
                                color: Theme.textMuted
                                font.family: App.monoFontFamily
                                font.pixelSize: 12
                            }
                            Item { Layout.fillWidth: true }

                            ActionButton {
                                pill: true
                                text: LocalJudge.running ? "运行中…" : "运行自测"
                                implicitHeight: 24
                                textPixelSize: 12
                                enabled: !LocalJudge.running && OJ.hasProblem
                                onClicked: root.runCustomTest()
                            }
                        }

                        RowLayout {
                            Layout.fillWidth: true
                            spacing: 10

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 0

                                FieldLabel { text: "自测输入" }
                                TextArea {
                                    id: customInput
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 84
                                    placeholderText: "输入自定义测试数据（可留空）"
                                    text: root.customInputText
                                    onTextChanged: root.customInputText = text
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    color: Theme.textPrimary
                                    placeholderTextColor: Theme.textMuted
                                    font.family: App.monoFontFamily
                                    font.pixelSize: 14
                                    leftPadding: 10
                                    rightPadding: 10
                                    topPadding: 7
                                    bottomPadding: 7
                                    clip: true
                                    background: Rectangle {
                                        color: "#04080D"
                                        radius: 8
                                        border.width: 1
                                        border.color: customInput.activeFocus
                                                      ? Qt.rgba(0.31, 0.85, 1.0, 0.45)
                                                      : Qt.rgba(0.31, 0.85, 1.0, 0.18)
                                    }
                                }
                            }

                            ColumnLayout {
                                Layout.fillWidth: true
                                Layout.preferredWidth: 1
                                Layout.alignment: Qt.AlignTop
                                spacing: 0

                                FieldLabel { text: "自测输出" }
                                SampleWell {
                                    text: customCard.customResult.actualOutput !== undefined
                                          ? customCard.customResult.actualOutput : ""
                                    placeholder: "运行后在这里查看自测输出"
                                    maxTextHeight: 70
                                    Layout.minimumHeight: 84
                                }
                            }
                        }
                    }
                }
            }
        }

        Text {
            visible: !OJ.hasProblem
            Layout.fillWidth: true
            Layout.fillHeight: true
            text: OJ.hasProblem
                  ? "当前题目没有公开样例，无法进行本地样例评测。"
                  : "加载题目后，这里会显示公开样例。"
            color: Theme.textMuted
            font.pixelSize: 14
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
            wrapMode: Text.Wrap
        }
    }
}

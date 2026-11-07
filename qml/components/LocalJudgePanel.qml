import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import ContestIDE 1.0
import ContestIDE.Backend 1.0

Rectangle {
    id: root

    color: Theme.panelBackground
    border.width: 1
    border.color: Theme.border
    clip: true

    // This panel is a small bottom sheet of its own.  Its maximum is the
    // ordinary (non-dragged) height supplied by ProblemSheet; dragging can
    // only collapse it or restore it up to that height.
    property real collapsedHeight: 48
    property real maxPanelHeight: 220
    property real panelHeight: maxPanelHeight
    property bool dragging: false
    property bool dragHovered: false
    property real dragStartHeight: 0
    property real dragStartPointerY: 0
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

    Behavior on panelHeight {
        enabled: !root.dragging
        NumberAnimation {
            duration: root.snapDuration
            easing.type: Easing.OutCubic
        }
    }

    function localPointerY(mouseArea, mouse) {
        return mouseArea.mapToItem(root.parent, mouse.x, mouse.y).y
    }

    function beginLocalDrag(mouseArea, mouse) {
        dragging = true
        panelHeight = Math.max(collapsedHeight,
            Math.min(maxPanelHeight, height))
        dragStartHeight = panelHeight
        dragStartPointerY = localPointerY(mouseArea, mouse)
        dragSamples = [{ t: Date.now(), y: dragStartPointerY }]
    }

    function sampleLocalDrag(y) {
        const now = Date.now()
        const samples = dragSamples.slice()
        samples.push({ t: now, y: y })
        while (samples.length > 2 && now - samples[0].t > 120)
            samples.shift()
        dragSamples = samples
    }

    function endLocalDrag(pointerY) {
        if (!dragging)
            return
        sampleLocalDrag(pointerY)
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
                velocity = (last.y - first.y) / dt
        }

        const moved = Math.abs(pointerY - dragStartPointerY)
        let target = Math.max(collapsedHeight,
            Math.min(maxPanelHeight, panelHeight))
        if (moved >= 20 && Math.abs(velocity) >= 850) {
            target = velocity < 0 ? maxPanelHeight : collapsedHeight
        } else if (panelHeight < collapsedHeight + 30) {
            target = collapsedHeight
        } else if (panelHeight > maxPanelHeight - 30) {
            target = maxPanelHeight
        }

        dragSamples = []
        dragging = false
        snapDuration = Math.min(260, Math.max(170, 170 + Math.abs(velocity) / 35))
        panelHeight = target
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

    // Drag the local-sample header down to collapse, or up to restore its
    // original (non-dragged) height.  It is deliberately independent from the
    // ProblemSheet drag handle.
    MouseArea {
        id: localDragArea
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        height: 34
        z: 10
        acceptedButtons: Qt.LeftButton
        hoverEnabled: true
        preventStealing: true
        cursorShape: Qt.SizeVerCursor

        onHoveredChanged: root.dragHovered = containsMouse
        onPressed: function(mouse) {
            root.beginLocalDrag(localDragArea, mouse)
        }
        onPositionChanged: function(mouse) {
            if (!root.dragging)
                return
            const y = root.localPointerY(localDragArea, mouse)
            root.panelHeight = Math.max(root.collapsedHeight,
                Math.min(root.maxPanelHeight,
                    root.dragStartHeight - (y - root.dragStartPointerY)))
            root.sampleLocalDrag(y)
        }
        onReleased: function(mouse) {
            root.endLocalDrag(root.localPointerY(localDragArea, mouse))
        }
        onCanceled: {
            root.dragging = false
            root.panelHeight = Math.max(root.collapsedHeight,
                Math.min(root.maxPanelHeight, root.panelHeight))
        }
        onDoubleClicked: {
            root.panelHeight = root.panelHeight <= root.collapsedHeight + 1
                ? root.maxPanelHeight : root.collapsedHeight
        }

        ToolTip.visible: containsMouse
        ToolTip.delay: 450
        ToolTip.text: "拖动调整本地样例高度，双击收起/展开"
    }

    Rectangle {
        id: localDragIndicator
        width: 40
        height: 4
        radius: 2
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: parent.top
        anchors.topMargin: 6
        z: 9
        color: root.dragHovered || root.dragging
               ? Theme.textSecondary : Theme.borderStrong
        opacity: root.dragHovered || root.dragging ? 1 : 0.85
        Behavior on color { ColorAnimation { duration: Theme.durationFast } }
        Behavior on opacity { NumberAnimation { duration: Theme.durationFast } }
    }

    ColumnLayout {
        anchors.fill: parent
        anchors.leftMargin: 12
        anchors.rightMargin: 12
        anchors.bottomMargin: 12
        anchors.topMargin: 16
        spacing: 7

        RowLayout {
            Layout.fillWidth: true
            spacing: 8

            Text {
                text: "本地样例"
                color: Theme.textPrimary
                font.pixelSize: 16
                font.weight: Font.DemiBold
            }
            Text {
                text: OJ.samples.length > 0 ? (OJ.samples.length + " 组") : ""
                color: Theme.textMuted
                font.pixelSize: 13
            }
            Item { Layout.fillWidth: true }
            Text {
                text: LocalJudge.status
                color: LocalJudge.running ? Theme.accent : Theme.textMuted
                font.pixelSize: 13
                elide: Text.ElideRight
                Layout.maximumWidth: 420
            }
        }

        ListView {
            id: list
            Layout.fillWidth: true
            Layout.fillHeight: true
            clip: true
            spacing: 6
            model: OJ.samples
            visible: OJ.hasProblem
            ScrollBar.vertical: ThinScrollBar {}

            delegate: Rectangle {
                id: delegateRoot
                width: list.width
                height: Math.max(176, columns.implicitHeight + 24)
                radius: Theme.radiusSmall
                color: index % 2 === 0 ? Theme.surface : Theme.panelBackground
                border.width: 1
                border.color: Theme.border

                property var result: LocalJudge.results.length > index
                                      ? LocalJudge.results[index] : ({})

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
                    x: 12
                    y: 9
                    width: parent.width - 24
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            text: "样例 " + (index + 1)
                            color: Theme.textPrimary
                            font.pixelSize: 15
                            font.weight: Font.Medium
                        }
                        Text {
                            text: root.statusLabel(delegateRoot.result.status)
                            color: root.statusColor(delegateRoot.result.status)
                            font.pixelSize: 13
                        }
                        Text {
                            visible: delegateRoot.result.timeMs !== undefined
                            text: delegateRoot.result.timeMs !== undefined
                                  ? (delegateRoot.result.timeMs + " ms") : ""
                            color: Theme.textMuted
                            font.pixelSize: 12
                        }
                        Item { Layout.fillWidth: true }

                        AbstractButton {
                            width: 54
                            height: 24
                            onClicked: {
                                copyInput.selectAll()
                                copyInput.copy()
                            }
                            contentItem: Text {
                                text: "复制输入"
                                color: Theme.textMuted
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignRight
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: null
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                        AbstractButton {
                            width: 54
                            height: 24
                            onClicked: {
                                copyOutput.selectAll()
                                copyOutput.copy()
                            }
                            contentItem: Text {
                                text: "复制输出"
                                color: Theme.textMuted
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignRight
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: null
                            HoverHandler { cursorShape: Qt.PointingHandCursor }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        // Left: input.  Right: expected output and the actual
                        // program output obtained by the local judge.
                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0.46 * columns.width
                            Layout.minimumWidth: 160
                            implicitHeight: inputColumn.implicitHeight + 14
                            radius: 6
                            color: Theme.editorBackground
                            border.width: 1
                            border.color: Theme.border
                            clip: true

                            ColumnLayout {
                                id: inputColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 8
                                spacing: 4

                                Text {
                                    text: "样例输入"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                }
                                ScrollView {
                                    id: inputScroll
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 112
                                    Layout.maximumHeight: 112
                                    clip: true
                                    background: null
                                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                    ScrollBar.vertical: ThinScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    TextArea {
                                        width: inputScroll.availableWidth
                                        text: modelData.input.length > 0
                                              ? modelData.input : "（空）"
                                        readOnly: true
                                        selectByMouse: true
                                        wrapMode: TextEdit.Wrap
                                        color: Theme.textPrimary
                                        font.family: App.monoFontFamily
                                        font.pixelSize: 15
                                        padding: 0
                                        background: null
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0.54 * columns.width
                            Layout.minimumWidth: 190
                            implicitHeight: outputColumn.implicitHeight + 14
                            radius: 6
                            color: Theme.editorBackground
                            border.width: 1
                            border.color: Theme.border
                            clip: true

                            ColumnLayout {
                                id: outputColumn
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 8
                                spacing: 4

                                Text {
                                    text: "样例输出"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                }
                                ScrollView {
                                    id: expectedScroll
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 96
                                    Layout.maximumHeight: 96
                                    clip: true
                                    background: null
                                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                    ScrollBar.vertical: ThinScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    TextArea {
                                        width: expectedScroll.availableWidth
                                        text: modelData.expectedOutput.length > 0
                                              ? modelData.expectedOutput : "（空）"
                                        readOnly: true
                                        selectByMouse: true
                                        wrapMode: TextEdit.Wrap
                                        color: Theme.textPrimary
                                        font.family: App.monoFontFamily
                                        font.pixelSize: 15
                                        padding: 0
                                        background: null
                                    }
                                }

                                Rectangle {
                                    Layout.fillWidth: true
                                    height: 1
                                    color: Theme.border
                                }
                                Text {
                                    text: "实际运行输出"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                }
                                ScrollView {
                                    id: actualScroll
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 90
                                    Layout.maximumHeight: 90
                                    clip: true
                                    background: null
                                    visible: delegateRoot.result.status !== undefined
                                    ScrollBar.horizontal.policy: ScrollBar.AlwaysOff
                                    ScrollBar.vertical: ThinScrollBar {
                                        policy: ScrollBar.AsNeeded
                                    }

                                    TextArea {
                                        width: actualScroll.availableWidth
                                        text: delegateRoot.result.actualOutput !== undefined
                                              && delegateRoot.result.actualOutput.length > 0
                                              ? delegateRoot.result.actualOutput : "（空）"
                                        readOnly: true
                                        selectByMouse: true
                                        wrapMode: TextEdit.Wrap
                                        color: root.statusColor(delegateRoot.result.status)
                                        font.family: App.monoFontFamily
                                        font.pixelSize: 15
                                        padding: 0
                                        background: null
                                    }
                                }
                                Text {
                                    Layout.fillWidth: true
                                    visible: delegateRoot.result.status === undefined
                                    text: "运行样例后在这里显示程序的实际输出。"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                    wrapMode: Text.Wrap
                                }
                            }
                        }
                    }
                }
            }

            footer: Rectangle {
                id: customFooter
                width: list.width
                height: 228
                radius: Theme.radiusSmall
                color: Theme.surface
                border.width: 1
                border.color: Theme.border
                clip: true

                property var customResult: LocalJudge.results.length > OJ.samples.length
                                            ? LocalJudge.results[OJ.samples.length] : ({})

                ColumnLayout {
                    id: customColumns
                    x: 12
                    y: 9
                    width: parent.width - 24
                    spacing: 6

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 8

                        Text {
                            text: "自定义测试"
                            color: Theme.textPrimary
                            font.pixelSize: 15
                            font.weight: Font.DemiBold
                        }
                        Text {
                            text: root.statusLabel(customFooter.customResult.status)
                            color: root.statusColor(customFooter.customResult.status)
                            font.pixelSize: 13
                        }
                        Text {
                            visible: customFooter.customResult.timeMs !== undefined
                            text: customFooter.customResult.timeMs !== undefined
                                  ? (customFooter.customResult.timeMs + " ms") : ""
                            color: Theme.textMuted
                            font.pixelSize: 12
                        }
                        Item { Layout.fillWidth: true }
                        AbstractButton {
                            width: 90
                            height: 24
                            enabled: !LocalJudge.running && OJ.hasProblem
                            onClicked: root.runCustomTest()
                            contentItem: Text {
                                text: LocalJudge.running ? "运行中…" : "运行自测"
                                color: enabled ? Theme.accent : Theme.textMuted
                                font.pixelSize: 12
                                horizontalAlignment: Text.AlignHCenter
                                verticalAlignment: Text.AlignVCenter
                            }
                            background: Rectangle {
                                radius: Theme.radiusSmall
                                color: enabled ? Theme.buttonHover : "transparent"
                                border.width: 1
                                border.color: Theme.border
                            }
                            HoverHandler { cursorShape: enabled ? Qt.PointingHandCursor : Qt.ArrowCursor }
                        }
                    }

                    RowLayout {
                        Layout.fillWidth: true
                        spacing: 10

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0.46 * customColumns.width
                            Layout.minimumWidth: 160
                            implicitHeight: 150
                            radius: 6
                            color: Theme.editorBackground
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 8
                                spacing: 5

                                Text {
                                    text: "自测输入"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                }
                                TextArea {
                                    id: customInput
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 96
                                    placeholderText: "输入自定义测试数据（可留空）"
                                    text: root.customInputText
                                    onTextChanged: root.customInputText = text
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    color: Theme.textPrimary
                                    placeholderTextColor: Theme.textMuted
                                    font.family: App.monoFontFamily
                                    font.pixelSize: 15
                                    padding: 8
                                    clip: true
                                    background: Rectangle {
                                        color: Theme.background
                                        radius: 4
                                        border.width: 1
                                        border.color: customInput.activeFocus
                                                      ? Theme.accent : Theme.border
                                    }
                                }
                            }
                        }

                        Rectangle {
                            Layout.fillWidth: true
                            Layout.preferredWidth: 0.54 * customColumns.width
                            Layout.minimumWidth: 190
                            implicitHeight: 150
                            radius: 6
                            color: Theme.editorBackground
                            border.width: 1
                            border.color: Theme.border

                            ColumnLayout {
                                anchors.left: parent.left
                                anchors.right: parent.right
                                anchors.top: parent.top
                                anchors.margins: 8
                                spacing: 5

                                Text {
                                    text: "自测输出"
                                    color: Theme.textMuted
                                    font.pixelSize: 12
                                }
                                TextArea {
                                    Layout.fillWidth: true
                                    Layout.preferredHeight: 96
                                    text: customFooter.customResult.actualOutput !== undefined
                                          ? customFooter.customResult.actualOutput : ""
                                    readOnly: true
                                    selectByMouse: true
                                    wrapMode: TextEdit.Wrap
                                    color: Theme.textPrimary
                                    placeholderTextColor: Theme.textMuted
                                    placeholderText: "运行后在这里查看自测输出"
                                    font.family: App.monoFontFamily
                                    font.pixelSize: 15
                                    padding: 8
                                    clip: true
                                    background: Rectangle {
                                        color: Theme.background
                                        radius: 4
                                        border.width: 1
                                        border.color: Theme.border
                                    }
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

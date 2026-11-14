import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Pinnacle Road: a radial knowledge graph.  Business state lives in
// TopicGraphModel; this file is only presentation and hover choreography.
Item {
    id: page

    property bool fixtureMode: false
    property string previewNodeId: ""
    property string autoOpenProblem: ""
    property bool active: true
    property var nodeItems: []
    property string hoveredNodeId: ""
    property string panelNodeId: ""
    property int panelNodeIndex: -1
    property bool panelHovered: false
    property string collapseCandidate: ""
    property real floatClock: 0

    signal closed()
    signal problemActivated(string oj, string problemId)

    readonly property var panelInfo: panelNodeId.length > 0
        ? TopicSheets.graph.nodeInfo(panelNodeId) : ({})
    readonly property var panelProblems: panelNodeId.length > 0
        ? TopicSheets.graph.problemsForNode(panelNodeId) : []

    function initialize() {
        if (fixtureMode) {
            TopicSheets.loadFixture()
            TopicSheets.setSolvedProblems([])
        } else {
            TopicSheets.ensureLoaded()
            syncSolvedProblems()
        }
        Qt.callLater(function() {
            TopicSheets.graph.setViewport(width, height)
            previewFixturePath()
        })
    }

    function closePage() {
        closed()
    }

    function previewFixturePath() {
        if (!fixtureMode || previewNodeId.length === 0
                || !TopicSheets.ready)
            return
        const path = previewNodeId.split(",")
        for (let i = 0; i < path.length; ++i) {
            const id = path[i].trim()
            if (id.length > 0)
                nodeEntered(id)
        }
        if (autoOpenProblem.length > 0) {
            Qt.callLater(function() {
                page.problemActivated("luogu", page.autoOpenProblem)
            })
        }
    }

    function syncSolvedProblems() {
        if (fixtureMode)
            return
        TopicSheets.setSolvedProblems(KideAccount.solvedProblems.all())
    }

    function nodeEntered(nodeId) {
        collapseTimer.stop()
        hoveredNodeId = nodeId
        TopicSheets.graph.expandNode(nodeId)
        showPanel(nodeId)
    }

    function nodeExited(nodeId) {
        if (hoveredNodeId === nodeId)
            hoveredNodeId = ""
        collapseCandidate = nodeId
        collapseTimer.restart()
    }

    function showPanel(nodeId) {
        if (TopicSheets.graph.isNodeVisible(nodeId)) {
            panelNodeId = nodeId
            panelNodeIndex = TopicSheets.graph.indexForNode(nodeId)
        }
    }

    function hidePanel() {
        panelNodeId = ""
        panelNodeIndex = -1
        panelHovered = false
    }

    function collapseIfIdle() {
        if (panelHovered)
            return
        if (hoveredNodeId.length > 0
                && TopicSheets.graph.isDescendant(collapseCandidate, hoveredNodeId))
            return
        if (panelNodeId.length > 0
                && TopicSheets.graph.isDescendant(collapseCandidate, panelNodeId))
            return
        // Leaving the whole graph returns to the initial root + direct
        // children state.  This also avoids leaving stale multi-level branches
        // visible after the pointer has left every node and the panel.
        if (hoveredNodeId.length === 0) {
            TopicSheets.graph.collapseExpandedExceptRoot()
            hidePanel()
        }
    }

    function panelX() {
        if (panelNodeIndex < 0 || !nodeItems[panelNodeIndex])
            return Math.max(16, width / 2 - panel.width / 2)
        const node = nodeItems[panelNodeIndex]
        const center = node.centerX
        // Right-side nodes use the quiet upper-right margin.  A left-side card
        // here would cover the central graph and the newly revealed children.
        if (center > width * 0.55)
            return width - panel.width - 16
        let x = center + node.shapeWidth / 2 + 18
        if (x + panel.width > width - 16)
            x = center - node.shapeWidth / 2 - panel.width - 18
        return Math.max(16, Math.min(width - panel.width - 16, x))
    }

    function panelY() {
        if (panelNodeIndex < 0 || !nodeItems[panelNodeIndex])
            return Math.max(72, height / 2 - panel.height / 2)
        const node = nodeItems[panelNodeIndex]
        if (node.centerX > width * 0.55)
            return Math.max(64, node.centerY - panel.height - 18)
        let y = node.centerY - panel.height / 2
        return Math.max(64, Math.min(height - panel.height - 16, y))
    }

    onWidthChanged: Qt.callLater(function() { TopicSheets.graph.setViewport(width, height) })
    onHeightChanged: Qt.callLater(function() { TopicSheets.graph.setViewport(width, height) })

    Component.onCompleted: initialize()

    Connections {
        target: KideAccount.solvedProblems
        function onChanged() { page.syncSolvedProblems() }
    }

    Connections {
        target: TopicSheets
        function onGraphChanged() { Qt.callLater(function() { page.nodeItems = page.nodeItems }) }
        function onReadyChanged() {
            Qt.callLater(function() {
                TopicSheets.graph.setViewport(page.width, page.height)
                page.previewFixturePath()
            })
        }
    }

    Connections {
        target: TopicSheets.graph
        function onModelReset() { page.nodeItems = [] }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#080F1C" }
            GradientStop { position: 0.50; color: "#0B1729" }
            GradientStop { position: 1.0; color: "#050B14" }
        }
    }

    Canvas {
        anchors.fill: parent
        opacity: 0.65
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            for (let i = 0; i < 96; ++i) {
                const x = (i * 73 + 19) % Math.max(1, width)
                const y = (i * 113 + 47) % Math.max(1, height)
                const radius = i % 7 === 0 ? 1.2 : 0.65
                ctx.beginPath()
                ctx.arc(x, y, radius, 0, Math.PI * 2)
                ctx.fillStyle = i % 5 === 0 ? "rgba(120,180,255,0.32)"
                                            : "rgba(220,235,255,0.20)"
                ctx.fill()
            }
        }
    }

    // Very soft central ambience; no large glow card.
    Rectangle {
        width: Math.max(width, height) * 0.60
        height: width
        radius: width / 2
        anchors.centerIn: parent
        color: "#162B4D"
        opacity: 0.22
    }

    Canvas {
        id: edgeCanvas
        anchors.fill: parent
        opacity: 1
        property var edgeList: TopicSheets.graph.edges
        onEdgeListChanged: requestPaint()
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            const edges = edgeList || []
            for (let i = 0; i < edges.length; ++i) {
                const edge = edges[i]
                const a = page.nodeItems[edge.fromIndex]
                const b = page.nodeItems[edge.toIndex]
                if (!a || !b || !a.visible || !b.visible)
                    continue
                const active = a.hovered || b.hovered
                ctx.beginPath()
                ctx.moveTo(a.centerX, a.centerY)
                ctx.lineTo(b.centerX, b.centerY)
                ctx.lineWidth = active ? 1.7 : 1.0
                ctx.strokeStyle = active ? "rgba(143,210,255,0.72)"
                                         : "rgba(143,174,214,0.25)"
                ctx.stroke()
                // A tiny node-side light makes the network feel anchored.
                ctx.beginPath()
                ctx.arc(b.centerX, b.centerY, active ? 2.2 : 1.4, 0, Math.PI * 2)
                ctx.fillStyle = active ? "#9ED8FF" : "rgba(180,205,235,0.55)"
                ctx.fill()
            }
        }
    }

    FrameAnimation {
        running: page.active
        onTriggered: {
            page.floatClock += Math.min(frameTime, 0.05)
            edgeCanvas.requestPaint()
        }
    }

    Repeater {
        id: nodeRepeater
        model: TopicSheets.graph

        delegate: Item {
            id: nodeItem

            required property int nodeIndex
            required property string nodeId
            required property string name
            required property real nodeX
            required property real nodeY
            required property real nodeRadius
            required property string nodeState
            required property bool nodeVisible
            required property bool hasChildren
            required property int nodeDepth
            required property int ownDone
            required property int ownTotal

            readonly property bool hovered: page.hoveredNodeId === nodeId
            readonly property real shapeWidth: nodeRadius * 2 + 34
            readonly property real shapeHeight: nodeRadius * 2 + 34
            readonly property real centerX: x + width / 2
            readonly property real centerY: y + shapeHeight / 2
            property color stateColor: nodeState === "completed"
                ? "#35D47D" : (nodeState === "in_progress" ? "#FFD34D" : "#929BAA")
            property real floatPhase: (nodeIndex * 0.91) % (Math.PI * 2)
            property real floatAmplitude: nodeVisible
                ? Math.min(5, 2.2 + (nodeIndex % 4) * 0.75) : 0
            property real floatX: floatAmplitude
                * Math.sin(page.floatClock * 0.92 + floatPhase)
            property real floatY: floatAmplitude * 0.62
                * Math.cos(page.floatClock * 0.71 + floatPhase * 1.7)

            width: 190
            height: shapeHeight + 38
            x: nodeX - width / 2 + floatX
            y: nodeY - shapeHeight / 2 + floatY
            opacity: nodeVisible ? 1 : 0
            visible: opacity > 0.01
            scale: hovered ? 1.075 : 1.0
            transformOrigin: Item.Center
            z: hovered ? 20 : (nodeDepth === 0 ? 10 : 5)

            Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
            Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
            Behavior on stateColor {
                ColorAnimation { duration: 380; easing.type: Easing.InOutCubic }
            }

            Canvas {
                id: nodeShape
                width: nodeItem.shapeWidth
                height: nodeItem.shapeHeight
                x: (nodeItem.width - width) / 2
                y: 0
                onPaint: {
                    const ctx = getContext("2d")
                    ctx.clearRect(0, 0, width, height)
                    const cx = width / 2
                    const cy = height / 2
                    const radius = nodeItem.nodeRadius
                    const color = nodeItem.stateColor
                    const base = Qt.rgba(color.r, color.g, color.b, 1)

                    function polygon(r) {
                        ctx.beginPath()
                        if (nodeItem.nodeDepth <= 1) {
                            for (let i = 0; i < 6; ++i) {
                                const angle = -Math.PI / 2 + i * Math.PI / 3
                                const px = cx + Math.cos(angle) * r
                                const py = cy + Math.sin(angle) * r
                                if (i === 0) ctx.moveTo(px, py)
                                else ctx.lineTo(px, py)
                            }
                        } else {
                            ctx.arc(cx, cy, r, 0, Math.PI * 2)
                        }
                        ctx.closePath()
                    }

                    // Layered low-alpha rings instead of a blur shader.
                    for (let glow = 3; glow >= 1; --glow) {
                        polygon(radius + glow * 5.0)
                        ctx.fillStyle = Qt.rgba(color.r, color.g, color.b,
                                                nodeItem.hovered ? 0.035 + glow * 0.008
                                                                 : 0.022 + glow * 0.005)
                        ctx.fill()
                    }

                    polygon(radius)
                    const gradient = ctx.createRadialGradient(
                        cx - radius * 0.30, cy - radius * 0.35, radius * 0.08,
                        cx, cy, radius)
                    gradient.addColorStop(0, Qt.rgba(color.r, color.g, color.b, 0.36))
                    gradient.addColorStop(0.62, Qt.rgba(color.r, color.g, color.b, 0.18))
                    gradient.addColorStop(1, Qt.rgba(8 / 255, 18 / 255, 34 / 255, 0.88))
                    ctx.fillStyle = gradient
                    ctx.fill()

                    ctx.lineWidth = nodeItem.hovered ? 2.0 : 1.25
                    ctx.strokeStyle = Qt.rgba(color.r, color.g, color.b,
                                              nodeItem.hovered ? 1.0 : 0.82)
                    ctx.stroke()

                    // A quiet inner highlight; no simulated 3D bevel.
                    polygon(radius - 5)
                    ctx.lineWidth = 0.8
                    ctx.strokeStyle = Qt.rgba(255, 255, 255,
                                              nodeItem.hovered ? 0.22 : 0.10)
                    ctx.stroke()

                    ctx.beginPath()
                    ctx.arc(cx, cy, nodeItem.nodeDepth === 0 ? 3.2 : 2.0, 0, Math.PI * 2)
                    ctx.fillStyle = Qt.rgba(color.r, color.g, color.b,
                                            nodeItem.hovered ? 1.0 : 0.8)
                    ctx.fill()
                }

                Connections {
                    target: nodeItem
                    function onStateColorChanged() { nodeShape.requestPaint() }
                    function onHoveredChanged() { nodeShape.requestPaint() }
                    function onNodeRadiusChanged() { nodeShape.requestPaint() }
                    function onNodeDepthChanged() { nodeShape.requestPaint() }
                }
            }

            Text {
                x: 0
                y: nodeItem.shapeHeight + 2
                width: parent.width
                horizontalAlignment: Text.AlignHCenter
                text: nodeItem.name
                color: nodeItem.hovered ? "#FFFFFF" : "#C5D3E8"
                font.family: "Microsoft YaHei UI"
                font.pixelSize: nodeItem.nodeDepth === 0 ? 15 : 13
                font.weight: nodeItem.nodeDepth === 0 ? Font.DemiBold : Font.Medium
                elide: Text.ElideRight
                maximumLineCount: 1
                opacity: nodeItem.nodeVisible ? 1 : 0
            }

            Rectangle {
                visible: nodeItem.ownTotal > 0 && nodeItem.nodeVisible
                anchors.horizontalCenter: parent.horizontalCenter
                y: nodeItem.shapeHeight + 21
                width: progressText.implicitWidth + 12
                height: 17
                radius: 8
                color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                               nodeItem.stateColor.b, 0.12)
                border.width: 1
                border.color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                                      nodeItem.stateColor.b, 0.30)

                Text {
                    id: progressText
                    anchors.centerIn: parent
                    text: nodeItem.ownDone + "/" + nodeItem.ownTotal
                    color: nodeItem.stateColor
                    font.pixelSize: 10
                    font.family: "Microsoft YaHei UI"
                }
            }

            MouseArea {
                id: nodeHit
                anchors.fill: parent
                enabled: nodeItem.nodeVisible
                hoverEnabled: true
                acceptedButtons: Qt.LeftButton
                cursorShape: Qt.PointingHandCursor
                onEntered: page.nodeEntered(nodeItem.nodeId)
                onExited: page.nodeExited(nodeItem.nodeId)
                onClicked: page.showPanel(nodeItem.nodeId)
            }

            Component.onCompleted: {
                page.nodeItems[nodeItem.nodeIndex] = nodeItem
            }
            Component.onDestruction: {
                if (page.nodeItems[nodeItem.nodeIndex] === nodeItem)
                    page.nodeItems[nodeItem.nodeIndex] = null
            }
        }
    }

    // Problem panel, deliberately a sibling of the graph and above the edges.
    Rectangle {
        id: panel
        visible: page.panelNodeId.length > 0
        width: 306
        height: panelColumn.height + 28
        radius: 14
        color: Qt.rgba(10 / 255, 20 / 255, 35 / 255, 0.94)
        border.width: 1
        border.color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.34)
        opacity: visible ? 1 : 0
        scale: visible ? 1 : 0.975
        x: page.panelX()
        y: page.panelY()
        z: 100

        Behavior on opacity { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
        Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }

        Rectangle {
            anchors.fill: parent
            anchors.margins: -1
            radius: parent.radius + 1
            color: "transparent"
            border.width: 1
            border.color: Qt.rgba(80 / 255, 135 / 255, 195 / 255, 0.10)
        }

        MouseArea {
            anchors.fill: parent
            hoverEnabled: true
            acceptedButtons: Qt.NoButton
            onEntered: {
                page.panelHovered = true
                collapseTimer.stop()
            }
            onExited: {
                page.panelHovered = false
                if (page.hoveredNodeId.length === 0)
                    collapseTimer.restart()
            }
        }

        Column {
            id: panelColumn
            x: 16
            y: 14
            width: parent.width - 32
            spacing: 8

            Row {
                width: parent.width
                spacing: 8
                Text {
                    width: parent.width - status.width - 8
                    text: page.panelInfo.name ? page.panelInfo.name : ""
                    color: "#F0F6FF"
                    font.family: "Microsoft YaHei UI"
                    font.pixelSize: 17
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Rectangle {
                    id: status
                    height: 20
                    width: statusText.implicitWidth + 12
                    radius: 10
                    color: Qt.rgba(panelAccent.r, panelAccent.g, panelAccent.b, 0.12)
                    border.width: 1
                    border.color: Qt.rgba(panelAccent.r, panelAccent.g,
                                          panelAccent.b, 0.36)
                    Text {
                        id: statusText
                        anchors.centerIn: parent
                        text: page.panelInfo.statusLabel ? page.panelInfo.statusLabel : ""
                        color: panelAccent
                        font.pixelSize: 10
                        font.family: "Microsoft YaHei UI"
                    }
                }
            }

            Text {
                width: parent.width
                text: "CSP-J · Knowledge node"
                color: "#7E91AA"
                font.pixelSize: 10
                font.family: "Microsoft YaHei UI"
            }

            Rectangle {
                width: parent.width
                height: 1
                color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.16)
            }

            Row {
                width: parent.width
                Text {
                    text: "当前进度"
                    color: "#93A8C3"
                    font.pixelSize: 11
                    font.family: "Microsoft YaHei UI"
                }
                Item { width: parent.width - 52 - progressValue.width; height: 1 }
                Text {
                    id: progressValue
                    text: (page.panelInfo.ownDone || 0) + " / "
                          + (page.panelInfo.ownTotal || 0)
                    color: panelAccent
                    font.pixelSize: 12
                    font.weight: Font.DemiBold
                    font.family: "Microsoft YaHei UI"
                }
            }

            Text {
                visible: page.panelInfo.unlocked === false
                width: parent.width
                text: page.panelInfo.lockedText
                      ? page.panelInfo.lockedText : "完成全部子知识点后解锁"
                color: "#9BAEC7"
                font.pixelSize: 11
                wrapMode: Text.WordWrap
                font.family: "Microsoft YaHei UI"
            }

            Rectangle {
                visible: page.panelInfo.unlocked !== false
                width: parent.width
                height: 1
                color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.16)
            }

            Repeater {
                model: page.panelProblems
                delegate: Rectangle {
                    required property var modelData
                    width: panelColumn.width
                    height: 34
                    radius: 7
                    color: rowMouse.containsMouse
                           ? Qt.rgba(104 / 255, 168 / 255, 235 / 255, 0.13)
                           : "transparent"
                    border.width: rowMouse.containsMouse ? 1 : 0
                    border.color: Qt.rgba(122 / 255, 184 / 255, 242 / 255, 0.22)

                    MouseArea {
                        id: rowMouse
                        anchors.fill: parent
                        hoverEnabled: true
                        cursorShape: Qt.PointingHandCursor
                        onClicked: page.problemActivated(modelData.oj,
                                                         modelData.problemId)
                    }

                    Row {
                        anchors.left: parent.left
                        anchors.leftMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        spacing: 8
                        Rectangle {
                            width: 34
                            height: 18
                            radius: 5
                            color: Qt.rgba(104 / 255, 146 / 255, 201 / 255, 0.14)
                            Text {
                                anchors.centerIn: parent
                                text: "LUOGU"
                                color: "#87A9D4"
                                font.pixelSize: 8
                                font.family: "Segoe UI"
                            }
                        }
                        Text {
                            text: modelData.problemId
                            color: modelData.completed ? "#35D47D" : "#DCE9FA"
                            font.pixelSize: 12
                            font.weight: Font.Medium
                            font.family: "Segoe UI"
                        }
                    }

                    Text {
                        anchors.right: parent.right
                        anchors.rightMargin: 10
                        anchors.verticalCenter: parent.verticalCenter
                        text: modelData.completed ? "已完成" : "未完成"
                        color: modelData.completed ? "#35D47D" : "#70839B"
                        font.pixelSize: 10
                        font.family: "Microsoft YaHei UI"
                    }
                }
            }

            Text {
                visible: page.panelInfo.unlocked !== false
                         && page.panelProblems.length === 0
                width: parent.width
                text: "暂无题目"
                color: "#7589A3"
                font.pixelSize: 11
                font.family: "Microsoft YaHei UI"
            }
        }
    }

    readonly property color panelAccent: {
        if (!page.panelInfo.state)
            return "#929BAA"
        if (page.panelInfo.state === "completed")
            return "#35D47D"
        if (page.panelInfo.state === "in_progress")
            return "#FFD34D"
        return "#929BAA"
    }

    Timer {
        id: collapseTimer
        interval: 500
        repeat: false
        onTriggered: page.collapseIfIdle()
    }

    Rectangle {
        anchors.fill: parent
        color: "transparent"
        border.width: 0
        z: -1
    }

    // Exit affordance is intentionally small and at the client-area corner.
    AbstractButton {
        id: closeButton
        z: 200
        x: 22
        y: 18
        width: 84
        height: 32
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: "返回"
        background: Rectangle {
            radius: 8
            color: closeButton.hovered
                   ? Qt.rgba(55 / 255, 87 / 255, 124 / 255, 0.42) : "transparent"
            border.width: 1
            border.color: closeButton.hovered
                          ? Qt.rgba(143 / 255, 190 / 255, 239 / 255, 0.28)
                          : "transparent"
        }
        contentItem: Text {
            text: "‹  返回"
            color: "#A9BDD5"
            font.pixelSize: 12
            font.family: "Microsoft YaHei UI"
            leftPadding: 10
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: page.closed()
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.horizontalCenter: parent.horizontalCenter
        z: 200
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "巅峰之路"
            color: "#E9F2FF"
            font.family: "Microsoft YaHei UI"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            font.letterSpacing: 1.5
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: TopicSheets.sheetName.length > 0 ? TopicSheets.sheetName
                                                   : "CSP-J"
            color: "#6F87A4"
            font.family: "Segoe UI"
            font.pixelSize: 10
            font.letterSpacing: 1.0
        }
    }

    Text {
        visible: !TopicSheets.ready
        anchors.centerIn: parent
        text: TopicSheets.error.length > 0 ? TopicSheets.error
                                           : "正在整理知识图谱…"
        color: "#A9BDD5"
        font.pixelSize: 13
        font.family: "Microsoft YaHei UI"
    }

    Text {
        visible: TopicSheets.ready && TopicSheets.warning.length > 0
                 && !fixtureMode
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 18
        anchors.bottomMargin: 14
        text: TopicSheets.warning
        color: "#7F93AC"
        font.pixelSize: 10
        font.family: "Microsoft YaHei UI"
    }
}

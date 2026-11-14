import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0

// Pinnacle Road: a radial, explorable CSP-J knowledge map.  The C++ model owns
// the curriculum and progress; this file owns camera, hover choreography and
// presentation only.
Item {
    id: page

    property bool fixtureMode: false
    property bool draftMode: false
    property string previewNodeId: ""
    property string autoOpenProblem: ""
    property bool active: true

    property var nodeItems: []
    property string hoveredNodeId: ""
    property string pinnedNodeId: ""
    property string panelNodeId: ""
    property int panelNodeIndex: -1
    property string collapseCandidate: ""
    property bool panelHovered: false
    property real floatClock: 0

    property real zoom: 1.0
    property real panX: 0
    property real panY: 0
    property bool initialFitDone: false
    property bool viewUserAdjusted: false
    property string lastClickedNodeId: ""
    property real lastClickedAt: 0
    readonly property real minZoom: 0.55
    readonly property real maxZoom: 2.0

    readonly property var panelInfo: panelNodeId.length > 0
        ? TopicSheets.graph.nodeInfo(panelNodeId) : ({})
    readonly property color panelAccent: {
        if (!panelInfo.state)
            return "#929BAA"
        if (panelInfo.state === "completed")
            return "#35D47D"
        if (panelInfo.state === "in_progress")
            return "#FFD34D"
        return "#929BAA"
    }

    signal closed()
    signal problemActivated(string oj, string problemId)
    signal problemsImported(var problems, string name)

    function initialize() {
        if (fixtureMode) {
            TopicSheets.loadFixture()
            TopicSheets.setSolvedProblems([])
        } else {
            TopicSheets.ensureLoaded()
            TopicSheets.sync()
            if (draftMode)
                TopicSheets.setSolvedProblems([])
            else
                syncSolvedProblems()
        }
        Qt.callLater(function() {
            TopicSheets.graph.setViewport(width, height)
            page.fitInitialView()
            page.previewFixturePath()
        })
    }

    function syncSolvedProblems() {
        if (fixtureMode || draftMode)
            return
        TopicSheets.setSolvedProblems(KideAccount.solvedProblems.all())
    }

    function resetView() {
        zoom = 1.0
        panX = 0
        panY = 0
    }

    function fitInitialView() {
        if (initialFitDone || !TopicSheets.ready || width < 100 || height < 100)
            return
        initialFitDone = true
        fitView()
    }

    function clampZoom(value) {
        return Math.max(minZoom, Math.min(maxZoom, value))
    }

    function problemSummary(problems) {
        const list = problems || []
        const ids = []
        for (let i = 0; i < Math.min(list.length, 8); ++i)
            ids.push(list[i].problemId)
        let text = ids.join("  ")
        if (list.length > 8)
            text += "  +" + (list.length - 8)
        return text
    }

    function focusNodeId() {
        return pinnedNodeId.length > 0 ? pinnedNodeId
            : (hoveredNodeId.length > 0 ? hoveredNodeId : panelNodeId)
    }

    function isInFocus(nodeId) {
        const focus = focusNodeId()
        if (!focus)
            return true
        return TopicSheets.graph.isDescendant(focus, nodeId)
            || TopicSheets.graph.isDescendant(nodeId, focus)
    }

    function zoomBy(factor, anchorX, anchorY) {
        const next = clampZoom(zoom * factor)
        if (Math.abs(next - zoom) < 0.0001)
            return
        viewUserAdjusted = true
        const ratio = next / zoom
        panX = anchorX - (anchorX - panX) * ratio
        panY = anchorY - (anchorY - panY) * ratio
        zoom = next
    }

    function fitView() {
        const bounds = TopicSheets.graph.visibleBounds()
        if (!bounds || bounds.length < 4) {
            resetView()
            return
        }
        const graphWidth = Math.max(1, bounds[2] - bounds[0])
        const graphHeight = Math.max(1, bounds[3] - bounds[1])
        const fit = Math.min((width - 150) / graphWidth,
                             (height - 220) / graphHeight)
        const next = clampZoom(Math.min(fit, 1.28))
        const centerX = (bounds[0] + bounds[2]) / 2
        const centerY = (bounds[1] + bounds[3]) / 2
        zoom = next
        panX = width / 2 - centerX * next
        panY = height / 2 - centerY * next
    }

    function nodeScreenX(node) {
        return node ? panX + node.centerX * zoom : width / 2
    }

    function nodeScreenY(node) {
        return node ? panY + node.centerY * zoom : height / 2
    }

    function nodeEntered(nodeId) {
        collapseTimer.stop()
        const previous = hoveredNodeId
        // Moving from a node into one of its descendants preserves that
        // branch.  Any other node-to-node move first removes sibling/unrelated
        // branches that the previous hover had revealed.
        const keepPreviousBranch = previous.length > 0
            && (previous === nodeId
                || TopicSheets.graph.isDescendant(previous, nodeId))
        if (!keepPreviousBranch && pinnedNodeId.length === 0)
            TopicSheets.graph.collapseToPath(nodeId)
        hoveredNodeId = nodeId
        TopicSheets.graph.expandNode(nodeId)
        TopicSheets.graph.setFocusNode(nodeId)
        showPanel(nodeId)
    }

    function nodeExited(nodeId) {
        if (hoveredNodeId === nodeId)
            hoveredNodeId = ""
        collapseCandidate = nodeId
        collapseTimer.restart()
    }

    function selectNode(nodeId) {
        if (nodeId.length === 0)
            return
        pinnedNodeId = nodeId
        hoveredNodeId = nodeId
        collapseTimer.stop()
        TopicSheets.graph.collapseToPath(nodeId)
        TopicSheets.graph.expandNode(nodeId)
        TopicSheets.graph.setFocusNode(nodeId)
        showPanel(nodeId)
    }

    function clickedNode(nodeId) {
        const now = Date.now()
        // A double-click emits clicked twice.  Keep the normal single-click
        // selection immediate, but do not re-run it for the second click.
        if (lastClickedNodeId === nodeId && now - lastClickedAt < 450)
            return
        lastClickedNodeId = nodeId
        lastClickedAt = now
        selectNode(nodeId)
    }

    function tryImportNode(nodeId) {
        const info = TopicSheets.graph.nodeInfo(nodeId)
        if (!info.canImport)
            return
        problemsImported(info.importProblems, info.name)
    }

    function showPanel(nodeId) {
        if (nodeId.length === 0 || !TopicSheets.graph.isNodeVisible(nodeId))
            return
        panelNodeId = nodeId
        panelNodeIndex = TopicSheets.graph.indexForNode(nodeId)
    }

    function hidePanel() {
        panelNodeId = ""
        panelNodeIndex = -1
        panelHovered = false
    }

    function clearSelection() {
        pinnedNodeId = ""
        hoveredNodeId = ""
        panelHovered = false
        hidePanel()
        TopicSheets.graph.setFocusNode("")
        TopicSheets.graph.collapseExpandedExceptRoot()
    }

    function collapseIfIdle() {
        if (panelHovered)
            return
        if (pinnedNodeId.length > 0) {
            showPanel(pinnedNodeId)
            return
        }
        if (hoveredNodeId.length > 0
                && hoveredNodeId !== collapseCandidate
                && TopicSheets.graph.isDescendant(collapseCandidate, hoveredNodeId))
            return
        if (panelNodeId.length > 0
                && panelNodeId !== collapseCandidate
                && TopicSheets.graph.isDescendant(collapseCandidate, panelNodeId))
            return
        if (hoveredNodeId.length === 0) {
            TopicSheets.graph.setFocusNode("")
            TopicSheets.graph.collapseExpandedExceptRoot()
            hidePanel()
        }
    }

    function previewFixturePath() {
        if ((!fixtureMode && !draftMode) || previewNodeId.length === 0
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

    function panelX() {
        const node = panelNodeIndex >= 0 ? nodeItems[panelNodeIndex] : null
        if (!node)
            return Math.max(16, width - panel.width - 18)
        // Put the card opposite the selected branch so it does not sit on top
        // of the children that were just revealed.
        return nodeScreenX(node) > width / 2
            ? 18 : Math.max(16, width - panel.width - 18)
    }

    onActiveChanged: {
        if (active && !fixtureMode && !draftMode) {
            TopicSheets.sync()
            syncSolvedProblems()
        }
    }

    onWidthChanged: Qt.callLater(function() {
        TopicSheets.graph.setViewport(width, height)
        if (!viewUserAdjusted)
            page.fitView()
    })
    onHeightChanged: Qt.callLater(function() {
        TopicSheets.graph.setViewport(width, height)
        if (!viewUserAdjusted)
            page.fitView()
    })
    Component.onCompleted: initialize()

    Connections {
        target: KideAccount.solvedProblems
        function onChanged() { page.syncSolvedProblems() }
    }

    Connections {
        target: TopicSheets
        function onGraphChanged() {
            Qt.callLater(function() {
                page.nodeItems = page.nodeItems
                if (edgeCanvas)
                    edgeCanvas.requestPaint()
            })
        }
        function onReadyChanged() {
            Qt.callLater(function() {
                TopicSheets.graph.setViewport(page.width, page.height)
                page.fitInitialView()
                page.previewFixturePath()
            })
        }
    }

    Connections {
        target: TopicSheets.graph
        function onModelReset() {
            page.nodeItems = []
            page.pinnedNodeId = ""
            page.hidePanel()
        }
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#070E19" }
            GradientStop { position: 0.52; color: "#0A1526" }
            GradientStop { position: 1.0; color: "#050A12" }
        }
    }

    Canvas {
        anchors.fill: parent
        opacity: 0.7
        onPaint: {
            const ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            ctx.strokeStyle = "rgba(120,160,210,0.035)"
            ctx.lineWidth = 1
            const step = 72
            for (let x = 0; x < width; x += step) {
                ctx.beginPath()
                ctx.moveTo(x, 0)
                ctx.lineTo(x, height)
                ctx.stroke()
            }
            for (let y = 0; y < height; y += step) {
                ctx.beginPath()
                ctx.moveTo(0, y)
                ctx.lineTo(width, y)
                ctx.stroke()
            }
            for (let i = 0; i < 70; ++i) {
                const x = (i * 97 + 31) % Math.max(1, width)
                const y = (i * 151 + 53) % Math.max(1, height)
                ctx.beginPath()
                ctx.arc(x, y, i % 9 === 0 ? 1.1 : 0.55, 0, Math.PI * 2)
                ctx.fillStyle = i % 6 === 0 ? "rgba(116,178,255,0.28)"
                                            : "rgba(220,235,255,0.14)"
                ctx.fill()
            }
        }
    }

    Rectangle {
        width: Math.max(width, height) * 0.64
        height: width
        radius: width / 2
        anchors.centerIn: parent
        color: "#17355A"
        opacity: 0.13
    }

    // Blank canvas drag.  It sits behind the graph so node hit-testing still
    // works, while empty-space drag pans and empty-space click deselects.
    MouseArea {
        id: viewportMouse
        anchors.fill: parent
        z: 1
        acceptedButtons: Qt.LeftButton
        property real lastX: 0
        property real lastY: 0
        property bool moved: false
        onPressed: function(mouse) {
            lastX = mouse.x
            lastY = mouse.y
            moved = false
        }
        onPositionChanged: function(mouse) {
            if (!pressed)
                return
            const dx = mouse.x - lastX
            const dy = mouse.y - lastY
            if (Math.abs(dx) + Math.abs(dy) > 2)
                moved = true
            if (moved) {
                page.viewUserAdjusted = true
                page.panX += dx
                page.panY += dy
                lastX = mouse.x
                lastY = mouse.y
            }
        }
        onClicked: {
            if (!moved)
                page.clearSelection()
        }
    }

    Item {
        id: graphLayer
        x: page.panX
        y: page.panY
        width: page.width
        height: page.height
        scale: page.zoom
        transformOrigin: Item.TopLeft
        z: 2

        Behavior on scale { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on x { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }
        Behavior on y { NumberAnimation { duration: 160; easing.type: Easing.OutCubic } }

        Canvas {
            id: edgeCanvas
            anchors.fill: parent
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
                        || a.nodeId === page.pinnedNodeId
                        || b.nodeId === page.pinnedNodeId
                    const inFocus = a.inFocus && b.inFocus
                    ctx.beginPath()
                    ctx.moveTo(a.centerX, a.centerY)
                    ctx.lineTo(b.centerX, b.centerY)
                    ctx.lineWidth = !inFocus ? 0.7
                        : (active ? 1.7 : (a.nodeDepth === 0 ? 1.2 : 0.85))
                    ctx.strokeStyle = !inFocus ? "rgba(143,174,214,0.055)"
                        : (active ? "rgba(144,211,255,0.72)"
                                  : (a.nodeDepth === 0
                                     ? "rgba(143,174,214,0.28)"
                                     : "rgba(143,174,214,0.19)"))
                    ctx.stroke()
                    if (inFocus) {
                        ctx.beginPath()
                        ctx.arc(b.centerX, b.centerY, active ? 2.2 : 1.2, 0, Math.PI * 2)
                        ctx.fillStyle = active ? "#A7DDFF" : "rgba(180,205,235,0.42)"
                        ctx.fill()
                    }
                }
            }
        }

        WheelHandler {
            acceptedDevices: PointerDevice.Mouse
            onWheel: function(event) {
                if (event.angleDelta.y !== 0) {
                    page.zoomBy(event.angleDelta.y > 0 ? 1.12 : 0.89,
                                page.width / 2, page.height / 2)
                    event.accepted = true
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
                required property int aggregateDone
                required property int aggregateTotal
                required property int childCount
                required property int siblingIndex
                required property int siblingCount

                readonly property bool hovered: page.hoveredNodeId === nodeId
                readonly property bool pinned: page.pinnedNodeId === nodeId
                readonly property bool inFocus: page.isInFocus(nodeId)
                readonly property bool labelVisible: (nodeDepth <= 1 && inFocus)
                    || (nodeDepth === 2 && inFocus && siblingCount <= 4)
                    || hovered || pinned
                    || (nodeDepth >= 2 && page.zoom > 1.35)
                readonly property real shapeWidth: nodeRadius * 2 + (nodeDepth <= 1 ? 28 : 12)
                readonly property real shapeHeight: nodeRadius * 2 + (nodeDepth <= 1 ? 28 : 12)
                readonly property real centerX: x + width / 2 + floatX
                readonly property real centerY: y + shapeHeight / 2 + floatY
                property color stateColor: nodeState === "completed"
                    ? "#35D47D" : (nodeState === "in_progress" ? "#FFD34D" : "#929BAA")
                property real floatPhase: (nodeIndex * 0.91) % (Math.PI * 2)
                property real floatAmplitude: nodeVisible
                    ? Math.min(6.5, 3.2 + (nodeIndex % 4) * 0.8) : 0
                property real floatX: floatAmplitude
                    * Math.sin(page.floatClock * 0.92 + floatPhase)
                property real floatY: floatAmplitude * 0.62
                    * Math.cos(page.floatClock * 0.71 + floatPhase * 1.7)

                width: nodeDepth <= 1 ? 176 : Math.max(52, nodeRadius * 2 + 16)
                height: shapeHeight + (labelVisible ? (nodeDepth <= 1 ? 42 : 18) : 8)
                x: nodeX - width / 2
                y: nodeY - shapeHeight / 2
                transform: Translate { x: nodeItem.floatX; y: nodeItem.floatY }
                opacity: nodeVisible ? (inFocus ? 1 : 0.22) : 0
                visible: opacity > 0.01
                scale: hovered ? 1.06 : 1.0
                transformOrigin: Item.Center
                z: hovered || pinned ? 20 : (nodeDepth === 0 ? 10 : 5)

                Behavior on opacity { NumberAnimation { duration: 220; easing.type: Easing.OutCubic } }
                Behavior on scale { NumberAnimation { duration: 180; easing.type: Easing.OutCubic } }
                Behavior on x { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
                Behavior on y { NumberAnimation { duration: 300; easing.type: Easing.OutCubic } }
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

                        for (let glow = 3; glow >= 1; --glow) {
                            polygon(radius + glow * 5.0)
                            ctx.fillStyle = Qt.rgba(color.r, color.g, color.b,
                                                    nodeItem.hovered ? 0.035 + glow * 0.008
                                                                     : 0.018 + glow * 0.004)
                            ctx.fill()
                        }

                        polygon(radius)
                        const gradient = ctx.createRadialGradient(
                            cx - radius * 0.30, cy - radius * 0.35, radius * 0.08,
                            cx, cy, radius)
                        gradient.addColorStop(0, Qt.rgba(color.r, color.g, color.b, 0.34))
                        gradient.addColorStop(0.62, Qt.rgba(color.r, color.g, color.b, 0.15))
                        gradient.addColorStop(1, Qt.rgba(8 / 255, 18 / 255, 34 / 255, 0.90))
                        ctx.fillStyle = gradient
                        ctx.fill()

                        ctx.lineWidth = nodeItem.hovered || nodeItem.pinned ? 2.0 : 1.2
                        ctx.strokeStyle = Qt.rgba(color.r, color.g, color.b,
                                                  nodeItem.hovered || nodeItem.pinned
                                                  ? 1.0 : 0.78)
                        ctx.stroke()

                        polygon(radius - 5)
                        ctx.lineWidth = 0.8
                        ctx.strokeStyle = Qt.rgba(255, 255, 255,
                                                  nodeItem.hovered ? 0.22 : 0.10)
                        ctx.stroke()

                        ctx.beginPath()
                        ctx.arc(cx, cy, nodeItem.nodeDepth === 0 ? 3.2 : 2.0, 0, Math.PI * 2)
                        ctx.fillStyle = Qt.rgba(color.r, color.g, color.b,
                                                nodeItem.hovered ? 1.0 : 0.78)
                        ctx.fill()
                    }

                    Connections {
                        target: nodeItem
                        function onStateColorChanged() { nodeShape.requestPaint() }
                        function onHoveredChanged() { nodeShape.requestPaint() }
                        function onPinnedChanged() { nodeShape.requestPaint() }
                        function onNodeRadiusChanged() { nodeShape.requestPaint() }
                        function onNodeDepthChanged() { nodeShape.requestPaint() }
                    }
                }

                Text {
                    x: nodeItem.nodeDepth <= 1 ? 0 : (parent.width - 100) / 2
                    y: nodeItem.shapeHeight + 1
                    width: nodeItem.nodeDepth <= 1 ? parent.width : 100
                    horizontalAlignment: Text.AlignHCenter
                    text: nodeItem.name
                    color: nodeItem.hovered || nodeItem.pinned ? "#FFFFFF" : "#AFC2D8"
                    font.family: "Microsoft YaHei UI"
                    font.pixelSize: nodeItem.nodeDepth === 0 ? 16
                        : (nodeItem.nodeDepth === 1 ? 12 : 9)
                    font.weight: nodeItem.nodeDepth <= 1 ? Font.DemiBold : Font.Medium
                    elide: Text.ElideRight
                    maximumLineCount: 1
                    visible: nodeItem.labelVisible
                    opacity: nodeItem.nodeVisible ? 1 : 0
                }
                Rectangle {
                    visible: nodeItem.aggregateTotal > 0 && nodeItem.nodeVisible
                             && nodeItem.nodeDepth <= 1 && nodeItem.inFocus
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: nodeItem.shapeHeight + 20
                    width: progressText.implicitWidth + 13
                    height: 17
                    radius: 8
                    color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                                   nodeItem.stateColor.b, 0.12)
                    border.width: 1
                    border.color: Qt.rgba(nodeItem.stateColor.r, nodeItem.stateColor.g,
                                          nodeItem.stateColor.b, 0.32)

                    Text {
                        id: progressText
                        anchors.centerIn: parent
                        text: nodeItem.aggregateDone + "/" + nodeItem.aggregateTotal
                        color: nodeItem.stateColor
                        font.pixelSize: 9
                        font.family: "Microsoft YaHei UI"
                    }
                }

                Text {
                    visible: nodeItem.nodeDepth >= 2 && nodeItem.nodeVisible
                             && nodeItem.inFocus
                    anchors.horizontalCenter: parent.horizontalCenter
                    y: (nodeItem.shapeHeight - height) / 2
                    text: nodeItem.siblingIndex + 1
                    color: nodeItem.hovered || nodeItem.pinned ? "#FFFFFF" : "#A9BDD5"
                    font.pixelSize: 8
                    font.family: "Segoe UI"
                    font.weight: Font.DemiBold
                }

                MouseArea {
                    anchors.fill: parent
                    enabled: nodeItem.nodeVisible
                    hoverEnabled: true
                    acceptedButtons: Qt.LeftButton
                    cursorShape: Qt.PointingHandCursor
                    onEntered: page.nodeEntered(nodeItem.nodeId)
                    onExited: page.nodeExited(nodeItem.nodeId)
                    onClicked: page.clickedNode(nodeItem.nodeId)
                    onDoubleClicked: page.tryImportNode(nodeItem.nodeId)
                }

                Component.onCompleted: page.nodeItems[nodeItem.nodeIndex] = nodeItem
                Component.onDestruction: {
                    if (page.nodeItems[nodeItem.nodeIndex] === nodeItem)
                        page.nodeItems[nodeItem.nodeIndex] = null
                }
            }
        }
    }

    // Fixed detail card.  It is outside the camera layer so text stays sharp
    // while the graph is zoomed.
    Rectangle {
        id: panel
        visible: page.panelNodeId.length > 0
        width: Math.min(540, Math.max(440, page.width * 0.38))
        height: Math.min(620, page.height - 104, panelColumn.height + 32)
        radius: 14
        color: Qt.rgba(9 / 255, 18 / 255, 32 / 255, 0.95)
        border.width: 1
        border.color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.32)
        x: page.panelX()
        y: 76
        z: 100

        HoverHandler {
            onHoveredChanged: {
                page.panelHovered = hovered
                if (hovered)
                    collapseTimer.stop()
                else if (page.hoveredNodeId.length === 0 && page.pinnedNodeId.length === 0)
                    collapseTimer.restart()
            }
        }

        Flickable {
            id: panelFlick
            anchors.fill: parent
            anchors.margins: 20
            contentWidth: width
            contentHeight: panelColumn.height
            clip: true
            boundsBehavior: Flickable.StopAtBounds

            ScrollBar.vertical: ScrollBar {
                policy: ScrollBar.AsNeeded
                width: 4
                contentItem: Rectangle {
                    implicitWidth: 3
                    radius: 1.5
                    color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.32)
                }
            }

            Column {
                id: panelColumn
                width: parent.width
                spacing: 12

                Row {
                    width: parent.width
                    spacing: 10
                    Text {
                        width: parent.width - panelStatus.width - 24
                        text: page.panelInfo.name || ""
                        color: "#F2F7FF"
                        font.family: "Microsoft YaHei UI"
                        font.pixelSize: 30
                        font.weight: Font.DemiBold
                        elide: Text.ElideRight
                    }
                    Rectangle {
                        id: panelStatus
                        height: 32
                        width: panelStatusText.implicitWidth + 20
                        radius: 16
                        color: Qt.rgba(page.panelAccent.r, page.panelAccent.g,
                                       page.panelAccent.b, 0.12)
                        border.width: 1
                        border.color: Qt.rgba(page.panelAccent.r, page.panelAccent.g,
                                              page.panelAccent.b, 0.36)
                        Text {
                            id: panelStatusText
                            anchors.centerIn: parent
                            text: page.panelInfo.statusLabel || ""
                            color: page.panelAccent
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                    }
                    AbstractButton {
                        width: 28
                        height: 30
                        hoverEnabled: true
                        background: null
                        contentItem: Text {
                            text: "×"
                            color: hovered ? "#E8F3FF" : "#768BA5"
                            font.pixelSize: 27
                            horizontalAlignment: Text.AlignHCenter
                        }
                        onClicked: page.clearSelection()
                    }
                }

                Text {
                    width: parent.width
                    text: page.panelInfo.pathText || ""
                    color: "#7187A1"
                    font.pixelSize: 17
                    font.family: "Microsoft YaHei UI"
                    wrapMode: Text.WordWrap
                    lineHeight: 1.1
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.15)
                }

                Row {
                    width: parent.width
                    spacing: 14
                    Column {
                        spacing: 2
                        Text {
                            text: "本知识点"
                            color: "#8EA4BE"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: (page.panelInfo.ownDone || 0) + " / "
                                  + (page.panelInfo.ownTotal || 0)
                            color: page.panelAccent
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                            font.weight: Font.DemiBold
                        }
                    }
                    Column {
                        spacing: 2
                        Text {
                            text: "全部关联"
                            color: "#8EA4BE"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: (page.panelInfo.aggregateDone || 0) + " / "
                                  + (page.panelInfo.aggregateTotal || 0)
                            color: "#C4D3E6"
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                        }
                    }
                    Column {
                        spacing: 2
                        Text {
                            text: "下级知识点"
                            color: "#8EA4BE"
                            font.pixelSize: 15
                            font.family: "Microsoft YaHei UI"
                        }
                        Text {
                            text: page.panelInfo.childCount || 0
                            color: "#C4D3E6"
                            font.pixelSize: 23
                            font.family: "Segoe UI"
                        }
                    }
                }

                Rectangle {
                    width: parent.width
                    height: 1
                    color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.15)
                }

                Text {
                    text: "本知识点题目"
                    color: "#B8C9DE"
                    font.pixelSize: 18
                    font.family: "Microsoft YaHei UI"
                    font.weight: Font.Medium
                }

                Repeater {
                    model: page.panelInfo.problems || []
                    delegate: Rectangle {
                        required property var modelData
                        width: panelColumn.width
                        height: 56
                        radius: 9
                        color: problemMouse.containsMouse
                               ? Qt.rgba(104 / 255, 168 / 255, 235 / 255, 0.11)
                               : "transparent"

                        MouseArea {
                            id: problemMouse
                            anchors.fill: parent
                            hoverEnabled: true
                            cursorShape: Qt.PointingHandCursor
                            onClicked: page.problemActivated(modelData.oj,
                                                             modelData.problemId)
                        }

                        Rectangle {
                            width: 9
                            height: 9
                            radius: 4.5
                            anchors.left: parent.left
                            anchors.leftMargin: 10
                            anchors.verticalCenter: parent.verticalCenter
                            color: modelData.completed ? "#35D47D" : "#60758E"
                        }
                        Text {
                            x: 28
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.problemId
                            color: modelData.completed ? "#35D47D" : "#DCE9FA"
                            font.pixelSize: 18
                            font.family: "Segoe UI"
                            font.weight: Font.Medium
                        }
                        Text {
                            x: 105
                            width: parent.width - 114
                            anchors.verticalCenter: parent.verticalCenter
                            text: modelData.title || ""
                            color: modelData.completed ? "#9ECDB4" : "#9FB2C8"
                            font.pixelSize: 17
                            font.family: "Microsoft YaHei UI"
                            elide: Text.ElideRight
                        }
                    }
                }

                Text {
                    visible: (page.panelInfo.problems || []).length === 0
                    text: "暂无直属题目"
                    color: "#6F849D"
                    font.pixelSize: 17
                    font.family: "Microsoft YaHei UI"
                }

                Rectangle {
                    visible: (page.panelInfo.children || []).length > 0
                    width: parent.width
                    height: 1
                    color: Qt.rgba(137 / 255, 180 / 255, 226 / 255, 0.15)
                }

                Text {
                    visible: (page.panelInfo.children || []).length > 0
                    text: "下级知识点"
                    color: "#B8C9DE"
                    font.pixelSize: 18
                    font.family: "Microsoft YaHei UI"
                    font.weight: Font.Medium
                }

                Repeater {
                    model: page.panelInfo.children || []
                    delegate: Column {
                        required property var modelData
                        width: panelColumn.width
                        spacing: 1

                        Rectangle {
                            width: parent.width
                            height: 48
                            radius: 8
                            color: childMouse.containsMouse
                                   ? Qt.rgba(104 / 255, 168 / 255, 235 / 255, 0.10)
                                   : "transparent"

                            MouseArea {
                                id: childMouse
                                anchors.fill: parent
                                hoverEnabled: true
                                cursorShape: Qt.PointingHandCursor
                                onClicked: page.selectNode(modelData.id)
                            }

                            Rectangle {
                                width: 9
                                height: 9
                                radius: 4.5
                                anchors.left: parent.left
                                anchors.leftMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                color: modelData.state === "completed" ? "#35D47D"
                                     : (modelData.state === "in_progress" ? "#FFD34D" : "#60758E")
                            }
                            Text {
                                x: 28
                                width: parent.width - 130
                                anchors.verticalCenter: parent.verticalCenter
                                text: (modelData.siblingIndex + 1) + "  " + modelData.name
                                color: "#C9D8EA"
                                font.pixelSize: 18
                                font.family: "Microsoft YaHei UI"
                                elide: Text.ElideRight
                            }
                            Text {
                                anchors.right: parent.right
                                anchors.rightMargin: 10
                                anchors.verticalCenter: parent.verticalCenter
                                text: (modelData.ownTotal || 0) + " 题"
                                color: "#7188A1"
                                font.pixelSize: 15
                                font.family: "Microsoft YaHei UI"
                            }
                        }

                        Text {
                            x: 28
                            width: parent.width - 34
                            text: page.problemSummary(modelData.problems)
                            visible: text.length > 0
                            color: "#7188A1"
                            font.pixelSize: 15
                            font.family: "Segoe UI"
                            elide: Text.ElideRight
                        }
                    }
                }

                Item { width: 1; height: 2 }
            }
        }
    }

    // Header and camera controls are outside the graph layer.
    AbstractButton {
        id: closeButton
        z: 300
        x: 20
        y: 16
        width: 78
        height: 30
        hoverEnabled: true
        focusPolicy: Qt.StrongFocus
        Accessible.role: Accessible.Button
        Accessible.name: "返回"
        background: Rectangle {
            radius: 7
            color: closeButton.hovered
                   ? Qt.rgba(55 / 255, 87 / 255, 124 / 255, 0.38) : "transparent"
        }
        contentItem: Text {
            text: "‹  返回"
            color: closeButton.hovered ? "#D6E8FA" : "#94AAC4"
            font.pixelSize: 11
            font.family: "Microsoft YaHei UI"
            verticalAlignment: Text.AlignVCenter
        }
        onClicked: page.closed()
    }

    Column {
        anchors.top: parent.top
        anchors.topMargin: 14
        anchors.horizontalCenter: parent.horizontalCenter
        z: 300
        spacing: 2
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "巅峰之路"
            color: "#EDF5FF"
            font.family: "Microsoft YaHei UI"
            font.pixelSize: 18
            font.weight: Font.DemiBold
            font.letterSpacing: 1.4
        }
        Text {
            anchors.horizontalCenter: parent.horizontalCenter
            text: "CSP-J  ·  知识图谱"
            color: "#647D99"
            font.family: "Microsoft YaHei UI"
            font.pixelSize: 9
            font.letterSpacing: 0.7
        }
    }

    Row {
        z: 300
        anchors.top: parent.top
        anchors.topMargin: 18
        anchors.right: parent.right
        anchors.rightMargin: 20
        spacing: 4

        Repeater {
            model: [
                { label: "−", action: "out" },
                { label: "+", action: "in" },
                { label: "适应", action: "fit" },
                { label: "复位", action: "reset" }
            ]
            delegate: AbstractButton {
                required property var modelData
                width: modelData.action === "fit" || modelData.action === "reset"
                    ? 36 : 28
                height: 28
                hoverEnabled: true
                background: Rectangle {
                    radius: 6
                    color: hovered ? Qt.rgba(55 / 255, 87 / 255, 124 / 255, 0.40)
                                   : Qt.rgba(12 / 255, 25 / 255, 43 / 255, 0.52)
                    border.width: 1
                    border.color: Qt.rgba(120 / 255, 160 / 255, 210 / 255, 0.15)
                }
                contentItem: Text {
                    text: modelData.label
                    color: hovered ? "#E4F1FF" : "#8FA6C1"
                    font.pixelSize: modelData.action === "fit"
                        || modelData.action === "reset" ? 9 : 15
                    font.family: "Microsoft YaHei UI"
                    horizontalAlignment: Text.AlignHCenter
                    verticalAlignment: Text.AlignVCenter
                }
                onClicked: {
                    if (modelData.action === "out")
                        page.zoomBy(0.86, page.width / 2, page.height / 2)
                    else if (modelData.action === "in")
                        page.zoomBy(1.16, page.width / 2, page.height / 2)
                    else if (modelData.action === "fit")
                        page.fitView()
                    else
                        page.resetView()
                }
            }
        }
    }

    Row {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 22
        anchors.bottomMargin: 16
        z: 300
        spacing: 14
        Repeater {
            model: [
                { color: "#929BAA", label: "未开始" },
                { color: "#FFD34D", label: "学习中" },
                { color: "#35D47D", label: "已完成" }
            ]
            delegate: Row {
                required property var modelData
                spacing: 5
                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    anchors.verticalCenter: parent.verticalCenter
                    color: modelData.color
                }
                Text {
                    text: modelData.label
                    color: "#6D829B"
                    font.pixelSize: 9
                    font.family: "Microsoft YaHei UI"
                }
            }
        }
    }

    Text {
        anchors.left: parent.left
        anchors.bottom: parent.bottom
        anchors.leftMargin: 22
        anchors.bottomMargin: 38
        z: 300
        text: "滚轮缩放  ·  拖动平移  ·  点击固定"
        color: "#536A84"
        font.pixelSize: 9
        font.family: "Microsoft YaHei UI"
    }

    Text {
        visible: !TopicSheets.ready
        anchors.centerIn: parent
        z: 400
        text: TopicSheets.error.length > 0 ? TopicSheets.error
                                           : "正在整理知识图谱…"
        color: "#A9BDD5"
        font.pixelSize: 13
        font.family: "Microsoft YaHei UI"
    }

    Text {
        visible: TopicSheets.ready && TopicSheets.warning.length > 0 && !fixtureMode
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        anchors.rightMargin: 18
        anchors.bottomMargin: 14
        z: 300
        text: TopicSheets.warning
        color: "#7F93AC"
        font.pixelSize: 9
        font.family: "Microsoft YaHei UI"
    }

    Timer {
        id: collapseTimer
        interval: 500
        repeat: false
        onTriggered: page.collapseIfIdle()
    }
}

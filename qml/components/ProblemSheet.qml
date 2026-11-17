import QtQuick
import QtQuick.Controls
import QtQuick.Layouts
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.Web 1.0

// Full-width bottom sheet over the editor/console workspace.  The root item
// has no pointer handlers; only the visible sheet surface is interactive, so a
// minimised sheet cannot steal clicks from the editor.
Item {
    id: root

    readonly property real maxSheetHeight: height
    readonly property bool minimized: !dragging && sheet.height <= headerHeight + 1
    property real sheetHeight: headerHeight
    readonly property real headerHeight: 56
    property real dragStartHeight: headerHeight
    property real dragStartPointerY: 0
    property bool dragging: false
    property var dragSamples: []
    property real lastMaxHeight: height
    property real snapDuration: 220
    property bool dragHovered: false
    property int pageReadyTicks: 0
    property bool nativeSuspended: false

    signal submitRequested()

    function clampSheet(value) {
        return Math.max(headerHeight, Math.min(maxSheetHeight, value))
    }

    function releaseNativeFocus() {
        problemWeb.releaseNativeFocus()
    }

    function openSheet() {
        if (!OJ.ensureAccessChoice())
            return
        sheetHeight = clampSheet(Math.max(headerHeight + 220, Math.round(height * 0.72)))
    }

    function minimizeSheet() {
        sheetHeight = headerHeight
    }

    function maximizeSheet() {
        if (!OJ.ensureAccessChoice())
            return
        sheetHeight = maxSheetHeight
    }

    function toggleSheet() {
        if (minimized)
            openSheet()
        else
            minimizeSheet()
    }

    function snapSheet() {
        if (sheetHeight > maxSheetHeight - 48)
            sheetHeight = maxSheetHeight
        else if (sheetHeight < headerHeight + 48)
            sheetHeight = headerHeight
        else
            sheetHeight = clampSheet(sheetHeight)
    }

    function beginDrag(pointerY) {
        // Stop an in-flight snap immediately, and use the *rendered* height as
        // the starting point.  Using the logical target height here would jump
        // if the user grabs the sheet during an animation.
        dragging = true
        sheetHeight = clampSheet(sheet.height)
        dragStartHeight = sheetHeight
        dragStartPointerY = pointerY
        dragSamples = [{ t: Date.now(), y: pointerY }]
    }

    function sampleDrag(pointerY) {
        const now = Date.now()
        const samples = dragSamples.slice()
        samples.push({ t: now, y: pointerY })
        while (samples.length > 2 && now - samples[0].t > 120)
            samples.shift()
        dragSamples = samples
    }

    function finishDrag(pointerY) {
        if (!dragging)
            return
        sampleDrag(pointerY)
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
        let target = clampSheet(sheetHeight)
        if (moved >= 25 && Math.abs(velocity) >= 900) {
            // Pointer coordinates grow downward: negative velocity means up.
            target = velocity < 0 ? maxSheetHeight : headerHeight
        } else if (sheetHeight > maxSheetHeight - 48) {
            target = maxSheetHeight
        } else if (sheetHeight < headerHeight + 48) {
            target = headerHeight
        }

        dragSamples = []
        dragging = false
        snapDuration = Math.min(280, Math.max(180, 180 + Math.abs(velocity) / 30))
        sheetHeight = clampSheet(target)
    }

    function cancelDrag() {
        if (!dragging)
            return
        dragging = false
        dragSamples = []
        snapSheet()
    }

    function loadProblem() {
        if (!OJ.ensureAccessChoice())
            return
        OJ.loadProblem(problemInput.text)
    }

    // Used by Pinnacle Road and other non-Luogu-specific navigation surfaces.
    function openProblem(oj, problemId) {
        if (!OJ.openProblem(oj, problemId))
            return false
        problemInput.text = problemId
        openSheet()
        return true
    }

    function scrollProblemToBottom() {
        if (problemWeb.available && problemWeb.html.length > 0)
            problemWeb.runJavaScript("window.scrollTo(0, document.body.scrollHeight)")
        else
            fallbackScroll.contentY = Math.max(0, fallbackScroll.contentHeight - fallbackScroll.height)
    }

    function scrollProblemToTop() {
        if (problemWeb.available && problemWeb.html.length > 0)
            problemWeb.runJavaScript("window.scrollTo(0, 0)")
        else
            fallbackScroll.contentY = 0
    }

    function runSamples() {
        if (!OJ.hasProblem)
            return
        const timeout = OJ.timeLimitMs > 0 ? Math.max(2000, OJ.timeLimitMs * 2) : 10000
        LocalJudge.runAll(App.currentSource(), OJ.samples, App.currentFilePath,
                          App.compilerPath, timeout)
    }

    function refreshNativeGeometry() {
        if (!problemWeb || !problemWeb.available)
            return
        problemWeb.refreshGeometry()
        problemWeb.ensureVisible()
        // Only notify the document after the debounced drag/size change has
        // settled; never dispatch a resize for each pointer move.
        if (!dragging)
            problemWeb.runJavaScript("window.dispatchEvent(new Event('resize'));")
    }

    function pageReadyRefresh() {
        refreshNativeGeometry()
        // First load can complete before Qt has applied the final body height;
        // repeat a few deferred reconciliations instead of waiting for a drag.
        pageReadyTicks = 0
        pageReadyTimer.restart()
    }

    function scheduleNativeRefresh() {
        nativeRefreshTimer.restart()
    }

    onHeightChanged: {
        if (!dragging) {
            if (lastMaxHeight > 0 && sheetHeight >= lastMaxHeight - 1)
                sheetHeight = height
            else if (sheetHeight > headerHeight + 1)
                sheetHeight = clampSheet(sheetHeight)
        }
        lastMaxHeight = height
        nativeRefreshTimer.restart()
    }
    onWidthChanged: nativeRefreshTimer.restart()
    onSheetHeightChanged: nativeRefreshTimer.restart()
    onVisibleChanged: {
        if (visible)
            nativeRefreshTimer.restart()
    }

    Timer {
        id: nativeRefreshTimer
        interval: 120
        repeat: false
        onTriggered: root.refreshNativeGeometry()
    }

    Timer {
        id: pageReadyTimer
        interval: 100
        repeat: true
        onTriggered: {
            root.refreshNativeGeometry()
            root.pageReadyTicks++
            if (root.pageReadyTicks >= 4)
                pageReadyTimer.stop()
        }
    }

    Connections {
        target: OJ

        function onProblemChanged() {
            if (OJ.hasProblem)
                root.openSheet()
        }

        function onLoadingChanged() {
            if (OJ.loading)
                root.openSheet()
        }
    }

    Rectangle {
        id: sheet
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.bottom: parent.bottom
        height: root.sheetHeight
        radius: Theme.radiusLarge
        // Deep-sea: minimised, the slab dissolves into the water and only the
        // centred capsule below is visible.  Expanded, it is a dark panel.
        color: root.minimized ? "transparent" : Theme.surface
        border.width: root.minimized ? 0 : 1
        border.color: Qt.rgba(0.43, 0.78, 0.86, 0.14)
        clip: true
        z: 50

        Behavior on color { ColorAnimation { duration: Theme.durationNormal } }

        Behavior on height {
            enabled: !root.dragging
            NumberAnimation {
                duration: root.snapDuration
                easing.type: Easing.OutCubic
            }
        }

        Rectangle {
            id: header
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: parent.top
            height: root.headerHeight
            color: root.minimized ? "transparent" : Theme.chrome
            clip: true

            Behavior on color { ColorAnimation { duration: Theme.durationNormal } }

            // Minimised capsule: purely visual, sized around the title row's
            // content and centred.  All drag/click handlers are unchanged and
            // still span the full header width.
            Rectangle {
                id: capsule
                visible: root.minimized
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.verticalCenter: parent.verticalCenter
                anchors.verticalCenterOffset: 6
                width: Math.min(parent.width - 24, 520)
                height: 32
                radius: 16
                color: Qt.rgba(0.027, 0.055, 0.086, 0.88)
                border.width: 1
                border.color: root.dragHovered
                              ? Qt.rgba(0.24, 0.94, 0.77, 0.30)
                              : Qt.rgba(0.47, 0.71, 0.78, 0.14)
                z: 0

                Behavior on border.color { ColorAnimation { duration: Theme.durationFast } }
            }

            // Drag surface behind the title/buttons.  Buttons are siblings on
            // top and therefore receive their clicks without starting a drag.
            Item {
                id: dragArea
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                height: 22
                // Above the title/button row; the row starts at y=22, so this
                // strip never covers an action button.
                z: 3

                MouseArea {
                    id: dragMouse
                    anchors.fill: parent
                    acceptedButtons: Qt.LeftButton
                    hoverEnabled: true
                    preventStealing: true
                    cursorShape: Qt.SizeVerCursor

                    onHoveredChanged: root.dragHovered = containsMouse
                    onPressed: function(mouse) {
                        const y = dragMouse.mapToItem(root, mouse.x, mouse.y).y
                        root.beginDrag(y)
                    }
                    onPositionChanged: function(mouse) {
                        if (!pressed || !root.dragging)
                            return
                        const y = dragMouse.mapToItem(root, mouse.x, mouse.y).y
                        root.sheetHeight = root.clampSheet(
                            root.dragStartHeight - (y - root.dragStartPointerY))
                        root.sampleDrag(y)
                    }
                    onReleased: function(mouse) {
                        const y = dragMouse.mapToItem(root, mouse.x, mouse.y).y
                        root.finishDrag(y)
                    }
                    onCanceled: root.cancelDrag()
                    onDoubleClicked: root.toggleSheet()
                }
            }

            Rectangle {
                id: dragIndicator
                width: 40
                height: 4
                radius: 2
                anchors.horizontalCenter: parent.horizontalCenter
                anchors.top: parent.top
                anchors.topMargin: 6
                color: root.dragHovered ? Theme.abyssGlow : Theme.borderStrong
                opacity: root.minimized ? (root.dragHovered ? 0.7 : 0) : (root.dragHovered ? 1 : 0.8)

                Behavior on color {
                    ColorAnimation { duration: Theme.durationFast }
                }
            }

            RowLayout {
                anchors.fill: parent
                anchors.leftMargin: root.minimized
                                    ? Math.max(18, (parent.width - capsule.width) / 2 + 16) : 18
                anchors.rightMargin: root.minimized
                                     ? Math.max(10, (parent.width - capsule.width) / 2 + 4) : 10
                anchors.topMargin: 22
                anchors.bottomMargin: 4
                spacing: 10
                z: 1

                Rectangle {
                    width: 6
                    height: 6
                    radius: 3
                    color: OJ.hasProblem ? Theme.abyssGlow : Theme.textMuted
                }

                Text {
                    id: sheetTitle
                    Layout.fillWidth: true
                    text: OJ.hasProblem
                          ? "洛谷 · " + OJ.problemId + " · " + OJ.problemTitle
                          : "洛谷 · 尚未选择题目"
                    color: Theme.textPrimary
                    font.pixelSize: 13
                    font.weight: Font.Medium
                    elide: Text.ElideRight

                    // The title row is also a drag surface.  The action buttons
                    // are siblings further right and keep their own handlers.
                    MouseArea {
                        anchors.fill: parent
                        acceptedButtons: Qt.LeftButton
                        hoverEnabled: true
                        preventStealing: true
                        cursorShape: Qt.SizeVerCursor

                        onHoveredChanged: root.dragHovered = containsMouse
                        onPressed: function(mouse) {
                            const y = mapToItem(root, mouse.x, mouse.y).y
                            root.beginDrag(y)
                        }
                        onPositionChanged: function(mouse) {
                            if (!pressed || !root.dragging)
                                return
                            const y = mapToItem(root, mouse.x, mouse.y).y
                            root.sheetHeight = root.clampSheet(
                                root.dragStartHeight - (y - root.dragStartPointerY))
                            root.sampleDrag(y)
                        }
                        onReleased: function(mouse) {
                            const y = mapToItem(root, mouse.x, mouse.y).y
                            root.finishDrag(y)
                        }
                        onCanceled: root.cancelDrag()
                        onDoubleClicked: root.toggleSheet()
                    }
                }

                Text {
                    text: OJ.loading ? "加载中…" : OJ.authStateText
                    color: OJ.loading ? Theme.accent : Theme.textMuted
                    font.pixelSize: 10
                }

                AbstractButton {
                    id: toggleButton
                    width: 30
                    height: 30
                    text: root.minimized ? "⌃" : "⌄"
                    onClicked: root.toggleSheet()

                    contentItem: Text {
                        text: root.minimized ? "⌃" : "⌄"
                        color: Theme.textSecondary
                        font.pixelSize: 17
                        horizontalAlignment: Text.AlignHCenter
                        verticalAlignment: Text.AlignVCenter
                    }
                    background: Rectangle {
                        radius: Theme.radiusSmall
                        color: toggleButton.hovered ? Theme.buttonHover : "transparent"
                    }
                    HoverHandler { cursorShape: Qt.PointingHandCursor }
                }
            }

            Rectangle {
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.bottom: parent.bottom
                height: 1
                color: Theme.border
                visible: !root.minimized
            }
        }

        Rectangle {
            id: body
            anchors.left: parent.left
            anchors.right: parent.right
            anchors.top: header.bottom
            height: Math.max(0, sheet.height - header.height)
            visible: height > 1
            color: Theme.surface
            clip: true

            ColumnLayout {
                anchors.fill: parent
                spacing: 0

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 64
                    color: Theme.surface

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 10

                        TextField {
                            id: problemInput
                            Layout.preferredWidth: 460
                            Layout.maximumWidth: 560
                            Layout.alignment: Qt.AlignVCenter
                            height: 40
                            placeholderText: "题号 P1001 / P17810 / B2007 或官方链接"
                            font.pixelSize: 15
                            color: Theme.textPrimary
                            placeholderTextColor: Theme.textMuted
                            selectByMouse: true
                            background: Rectangle {
                                color: Theme.background
                                radius: Theme.radiusSmall
                                border.width: 1
                                border.color: problemInput.activeFocus
                                              ? Theme.accent : Theme.border
                            }
                            onAccepted: root.loadProblem()
                        }

                        ActionButton {
                            text: OJ.loading ? "获取中…" : "加载"
                            compact: true
                            implicitWidth: 110
                            implicitHeight: 40
                            textPixelSize: 15
                            Layout.alignment: Qt.AlignVCenter
                            enabled: !OJ.loading
                            onClicked: root.loadProblem()
                        }

                        Item { Layout.fillWidth: true }
                    }
                }

                Item {
                    Layout.fillWidth: true
                    Layout.fillHeight: true
                    Layout.minimumHeight: 60

                    // The statement module itself is light; the surrounding
                    // ProblemSheet controls remain in the dark KIDE chrome.
                    Rectangle {
                        anchors.fill: parent
                        color: "#ffffff"
                        visible: OJ.hasProblem && !OJ.loading
                    }

                    // KaTeX/Markdown/remote-image renderer.  It uses a separate
                    // WebView2 profile so problem pages never see login cookies.
                    WebView2Item {
                        id: problemWeb
                        anchors.fill: parent
                        assetsDirectory: OJ.webAssetsDirectory
                        profileName: "problem"
                        html: OJ.problemHtml
                        visible: OJ.hasProblem && !OJ.loading
                                 && OJ.problemHtml.length > 0 && available
                                 && !root.nativeSuspended
                        onLoadFinished: function(success, error) {
                            if (!success) {
                                console.log("Problem render failed: " + error)
                                return
                            }
                            // First WebView2 paint can happen before the
                            // controller has the final native bounds.  Reconcile
                            // immediately and again after Qt finishes layout.
                            root.refreshNativeGeometry()
                            Qt.callLater(function() { root.pageReadyRefresh() })
                        }
                        onWidthChanged: {
                            if (width > 1)
                                root.scheduleNativeRefresh()
                        }
                        onHeightChanged: {
                            if (height > 1)
                                root.scheduleNativeRefresh()
                        }
                    }

                    // Graceful fallback for offscreen tests or a machine without
                    // the WebView2 runtime.  It is never shown on top of a live
                    // WebView2 page.
                    Flickable {
                        id: fallbackScroll
                        anchors.fill: parent
                        visible: !problemWeb.available || OJ.problemHtml.length === 0
                        clip: true
                        contentWidth: width
                        contentHeight: fallbackText.height + 32
                        boundsBehavior: Flickable.StopAtBounds
                        ScrollBar.vertical: ThinScrollBar {}

                        TextEdit {
                            id: fallbackText
                            x: Math.max(24, (fallbackScroll.width - width) / 2)
                            y: 16
                            width: Math.min(fallbackScroll.width - 48, 1040)
                            height: contentHeight
                            text: OJ.statementMarkdown
                            textFormat: TextEdit.MarkdownText
                            readOnly: true
                            selectByMouse: true
                            wrapMode: TextEdit.Wrap
                            color: "#1f2328"
                            selectionColor: "#b6d7ff"
                            selectedTextColor: "#1f2328"
                            font.pixelSize: 14
                            font.family: Qt.application.font.family
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: OJ.loading
                        text: "正在从洛谷获取公开题面…"
                        color: Theme.textSecondary
                        font.pixelSize: 12
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: !OJ.loading && !OJ.hasProblem
                        width: Math.min(parent.width - 80, 520)
                        text: OJ.errorText.length > 0
                              ? OJ.errorText
                              : "输入洛谷题号并点击“加载”，公开题面会显示在这里。"
                        color: OJ.errorText.length > 0 ? Theme.error : Theme.textMuted
                        font.pixelSize: 12
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignHCenter
                    }

                    Text {
                        anchors.centerIn: parent
                        visible: !OJ.loading && OJ.hasProblem && problemWeb.available
                                 && problemWeb.lastError.length > 0
                        width: Math.min(parent.width - 80, 560)
                        text: "题面渲染失败：" + problemWeb.lastError
                        color: Theme.error
                        font.pixelSize: 11
                        wrapMode: Text.Wrap
                        horizontalAlignment: Text.AlignHCenter
                    }
                }

                LocalJudgePanel {
                    id: localSamplePanel
                    Layout.fillWidth: true
                    Layout.minimumHeight: localSamplePanel.collapsedHeight
                    Layout.maximumHeight: localSamplePanel.maxPanelHeight
                    Layout.preferredHeight: localSamplePanel.panelHeight
                    maxPanelHeight: Math.min(340, Math.max(220, body.height * 0.38))
                    visible: OJ.hasProblem
                }

                Rectangle {
                    Layout.fillWidth: true
                    Layout.preferredHeight: 48
                    color: Theme.surface
                    border.width: 1
                    border.color: Theme.border

                    RowLayout {
                        anchors.fill: parent
                        anchors.leftMargin: 16
                        anchors.rightMargin: 12
                        spacing: 8

                        ActionButton {
                            text: LocalJudge.running ? "测试中…" : "运行全部样例"
                            compact: true
                            enabled: OJ.hasProblem && OJ.samples.length > 0
                                     && !LocalJudge.running && !OJ.loading
                            emphasized: true
                            onClicked: root.runSamples()
                        }
                    }
                }
            }
        }
    }
}

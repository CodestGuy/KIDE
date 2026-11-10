import QtQuick
import QtQuick.Controls
import KIDE 1.0
import KIDE.Backend 1.0
import KIDE.KStars 1.0

// Full-client-area K-star experience.  The Windows title bar is outside the
// Qt Quick scene and therefore remains native and functional while this item
// covers every other client-area pixel.
Item {
    id: root

    anchors.fill: parent
    focus: true
    visible: true

    property bool fixtureMode: false
    property var fixtureProblems: []
    property var repository: KideAccount.solvedProblems
    property bool blackDone: false
    property bool starsStarted: false
    property bool closing: false
    property bool dataReady: false
    property bool dataError: false
    property int totalStars: 0
    property bool hudVisible: false
    property bool overReturn: false
    property string statusText: ""

    signal closed()

    Keys.onEscapePressed: close()

    function dataList() {
        if (fixtureMode)
            return fixtureProblems || []
        return repository ? repository.all() : []
    }

    function canStartStars() {
        return blackDone && dataReady && !closing && !starsStarted
    }

    function startStars() {
        if (!canStartStars())
            return
        starsStarted = true
        starField.layoutSeed = fixtureMode ? "kstars-fixture"
                                           : (KideAccount.currentUserId.length > 0
                                              ? KideAccount.currentUserId : "kide")
        starField.started = true
    }

    function refreshData() {
        if (closing)
            return
        if (fixtureMode) {
            dataError = false
            dataReady = true
            statusText = ""
            applyData(fixtureProblems || [])
            return
        }
        if (!repository) {
            dataReady = false
            dataError = true
            statusText = "星空数据暂时不可用"
            return
        }
        if (!repository.ready) {
            if (repository.lastError.length > 0) {
                dataReady = false
                dataError = true
                statusText = repository.lastError
            } else {
                dataReady = false
                dataError = false
                statusText = "正在读取你的 K 星…"
            }
            loadingText.visible = blackDone && statusText.length > 0
            retryButton.visible = blackDone && dataError
            emptyText.visible = false
            return
        }
        dataError = false
        dataReady = true
        statusText = ""
        applyData(dataList())
        if (canStartStars())
            startStars()
    }

    function applyData(list) {
        totalStars = list ? list.length : 0
        starField.setProblems(list || [])
        loadingText.visible = false
        retryButton.visible = false
        emptyText.visible = blackDone && totalStars === 0
        if (canStartStars())
            startStars()
    }

    function onBlackComplete() {
        blackDone = true
        refreshData()
        if (dataReady && totalStars === 0)
            emptyText.visible = true
        if (canStartStars())
            startStars()
    }

    function close() {
        if (closing)
            return
        closing = true
        hudVisible = false
        retryButton.visible = false
        emptyText.visible = false
        loadingText.visible = false
        enterAnimation.stop()
        exitAnimation.start()
    }

    Component.onCompleted: {
        starField.started = false
        starField.setProblems([])
        mainArea.enabled = true
        forceActiveFocus()
        enterAnimation.start()
    }

    Connections {
        target: root.repository
        function onChanged() {
            if (root.visible && !root.fixtureMode)
                root.refreshData()
        }
        function onReadyChanged() {
            if (root.visible && !root.fixtureMode)
                root.refreshData()
        }
        function onSyncingChanged() {
            if (root.visible && !root.fixtureMode)
                root.refreshData()
        }
        function onLastErrorChanged() {
            if (root.visible && !root.fixtureMode)
                root.refreshData()
        }
    }

    Rectangle {
        id: blackLayer
        anchors.fill: parent
        color: "#000000"
        opacity: 0.0
    }

    KStarField {
        id: starField
        z: 1
        anchors.fill: parent
        visible: true
        opacity: 1.0
    }

    Text {
        id: loadingText
        anchors.centerIn: parent
        width: Math.min(540, parent.width - 64)
        horizontalAlignment: Text.AlignHCenter
        wrapMode: Text.Wrap
        text: root.statusText
        color: "#8B95A8"
        font.pixelSize: 13
        opacity: 0.92
        visible: false
    }

    Text {
        id: emptyText
        anchors.centerIn: parent
        width: Math.min(540, parent.width - 64)
        horizontalAlignment: Text.AlignHCenter
        text: "你的第一颗 K 星，还在等待被点亮。"
        color: "#7E8797"
        font.pixelSize: 14
        visible: false
    }

    AbstractButton {
        id: retryButton
        z: 3
        anchors.horizontalCenter: parent.horizontalCenter
        anchors.top: loadingText.bottom
        anchors.topMargin: 16
        width: 104
        height: 30
        text: "重试同步"
        visible: false
        onClicked: KideAccount.retrySolvedSync()

        contentItem: Text {
            text: retryButton.text
            color: "#AEB8C8"
            font.pixelSize: 12
            horizontalAlignment: Text.AlignHCenter
            verticalAlignment: Text.AlignVCenter
        }
        background: Rectangle {
            radius: 5
            color: retryButton.hovered ? "#1B2230" : "transparent"
            border.width: 1
            border.color: retryButton.hovered ? "#46536A" : "#2B3444"
        }
    }

    // The only persistent-looking UI is a quiet top-right HUD; it is hidden
    // until the pointer enters the hot zone.
    Item {
        id: hud
        z: 5
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.rightMargin: 26
        anchors.topMargin: 22
        width: 190
        height: 68
        opacity: root.hudVisible ? 1.0 : 0.0
        visible: opacity > 0.01

        Behavior on opacity {
            NumberAnimation { duration: 220; easing.type: Easing.OutCubic }
        }

        Text {
            anchors.right: parent.right
            anchors.top: parent.top
            text: root.dataReady ? ("我的 K 星 · " + root.totalStars)
                                 : "我的 K 星 · …"
            color: "#A9B3C5"
            font.pixelSize: 12
            font.letterSpacing: 0.6
        }

        AbstractButton {
            id: returnButton
            anchors.right: parent.right
            anchors.top: parent.top
            anchors.topMargin: 28
            width: 92
            height: 28
            text: "返回 IDE"
            focusPolicy: Qt.NoFocus
            onClicked: root.close()

            contentItem: Text {
                text: returnButton.text
                color: returnButton.hovered ? "#DCE5F2" : "#8E99AC"
                font.pixelSize: 11
                horizontalAlignment: Text.AlignHCenter
                verticalAlignment: Text.AlignVCenter
            }
            background: Rectangle {
                radius: 4
                color: returnButton.hovered ? "#151C27" : "transparent"
                border.width: 1
                border.color: returnButton.hovered ? "#46536A" : "#222B39"
            }
        }
    }

    MouseArea {
        id: mainArea
        anchors.fill: parent
        hoverEnabled: true
        acceptedButtons: Qt.AllButtons
        onClicked: {}
        onPositionChanged: function(mouse) {
            root.hudVisible = mouse.x > width - 270 && mouse.y < 150
            if (root.hudVisible)
                hudHideTimer.restart()
        }
        onExited: hudHideTimer.restart()
    }

    Timer {
        id: hudHideTimer
        interval: 2600
        repeat: false
        onTriggered: root.hudVisible = false
    }

    SequentialAnimation {
        id: enterAnimation
        NumberAnimation {
            target: blackLayer
            property: "opacity"
            from: 0.0
            to: 1.0
            duration: 650
            easing.type: Easing.InOutQuad
        }
        ScriptAction { script: root.onBlackComplete() }
    }

    SequentialAnimation {
        id: exitAnimation
        NumberAnimation {
            target: starField
            property: "opacity"
            from: starField.opacity
            to: 0.0
            duration: 280
            easing.type: Easing.InOutQuad
        }
        ScriptAction { script: starField.started = false }
        NumberAnimation {
            target: blackLayer
            property: "opacity"
            from: blackLayer.opacity
            to: 0.0
            duration: 380
            easing.type: Easing.InOutQuad
        }
        ScriptAction { script: root.closed() }
    }
}

import QtQuick
import QtQuick.Controls
import KIDE.Backend 1.0

// The KIDE trophy gallery.  It covers only the client area; the native Windows
// title bar remains outside this Item.  All skin identities and counts come
// from the server-backed model; this page only lays out the official catalog.
Item {
    id: root

    anchors.fill: parent
    focus: true
    visible: true

    property bool fixtureMode: false
    property var fixtureProblems: []
    property bool closing: false
    opacity: 0

    signal closed()

    function colorTitle(color) {
        switch (color) {
        case "gray": return "暂无评定"
        case "red": return "入门"
        case "orange": return "普及−"
        case "yellow": return "普及"
        case "green": return "普及+/提高−"
        case "cyan": return "提高"
        case "blue": return "提高+/省选−"
        case "purple": return "省选/NOI−"
        case "black": return "NOI/NOI+/CTS"
        default: return "K 星"
        }
    }

    function close() {
        if (closing)
            return
        closing = true
        exitAnimation.start()
    }

    Keys.onEscapePressed: close()

    Component.onCompleted: {
        if (fixtureMode)
            KStars.model.applyFixture(fixtureProblems ? fixtureProblems.length : 0)
        else
            KStars.refresh()
        forceActiveFocus()
        enterAnimation.start()
    }

    Rectangle {
        anchors.fill: parent
        color: "#0B101A"
    }

    Rectangle {
        anchors.fill: parent
        gradient: Gradient {
            GradientStop { position: 0.0; color: "#111827" }
            GradientStop { position: 0.42; color: "#0D1420" }
            GradientStop { position: 1.0; color: "#080C14" }
        }
    }

    // A barely-there centre light keeps the black background from looking
    // flat without turning the page into a particle scene.
    Rectangle {
        anchors.centerIn: parent
        width: Math.min(parent.width * 0.78, 1240)
        height: Math.min(parent.height * 0.86, 900)
        radius: width / 2
        color: "#111827"
        opacity: 0.28
    }

    Text {
        anchors.top: parent.top
        anchors.topMargin: 28
        anchors.right: parent.right
        anchors.rightMargin: 34
        text: root.fixtureMode
              ? "K 星陈列馆"
              : ("K 星陈列馆 · " + KStars.model.totalOwned)
        color: "#6F7C91"
        font.pixelSize: 12
        font.letterSpacing: 1.2
    }

    ListView {
        id: gallery
        anchors.left: parent.left
        anchors.right: parent.right
        anchors.top: parent.top
        anchors.topMargin: 70
        anchors.bottom: parent.bottom
        anchors.bottomMargin: 20
        anchors.leftMargin: 30
        anchors.rightMargin: 30
        clip: true
        spacing: 16
        model: KStars.model.categories
        boundsBehavior: Flickable.StopAtBounds
        ScrollBar.vertical: ScrollBar {
            policy: ScrollBar.AsNeeded
            width: 4
        }

        delegate: Item {
            id: category
            required property string color
            required property string colorHex
            required property var skins
            width: gallery.width
            height: 232

            Rectangle {
                anchors.left: parent.left
                anchors.top: parent.top
                width: 22
                height: 2
                color: category.color === "black" ? "#9AA6B8" : category.colorHex
                opacity: 0.85
            }

            Text {
                anchors.left: parent.left
                anchors.leftMargin: 34
                anchors.top: parent.top
                anchors.topMargin: -4
                text: root.colorTitle(category.color)
                color: category.color === "black" ? "#9AA6B8" : category.colorHex
                font.pixelSize: 18
                font.weight: Font.DemiBold
            }

            ListView {
                id: skinStrip
                anchors.left: parent.left
                anchors.right: parent.right
                anchors.top: parent.top
                anchors.topMargin: 32
                height: 196
                orientation: ListView.Horizontal
                spacing: 12
                clip: true
                model: category.skins
                boundsBehavior: Flickable.StopAtBounds
                reuseItems: true

                WheelHandler {
                    // The page remains vertically scrollable even when the
                    // pointer is over a horizontal trophy strip.  Shift or a
                    // trackpad horizontal gesture scrolls the strip itself.
                    onWheel: function(event) {
                        const horizontal = (event.modifiers & Qt.ShiftModifier)
                                || Math.abs(event.angleDelta.x) > Math.abs(event.angleDelta.y)
                        if (horizontal) {
                            const delta = event.angleDelta.x !== 0
                                    ? event.angleDelta.x : event.angleDelta.y
                            skinStrip.contentX = Math.max(0,
                                Math.min(skinStrip.contentWidth - skinStrip.width,
                                         skinStrip.contentX - delta))
                        } else {
                            const maxY = Math.max(0, gallery.contentHeight - gallery.height)
                            gallery.contentY = Math.max(0,
                                Math.min(maxY, gallery.contentY - event.angleDelta.y))
                        }
                        event.accepted = true
                    }
                }

                delegate: Item {
                    id: slot
                    required property string skinId
                    required property string color
                    required property string kind
                    required property string thumbnail
                    required property int count
                    required property bool owned
                    width: 152
                    height: 192

                    property bool hovered: false
                    property bool thumbError: false

                    Rectangle {
                        id: plate
                        anchors.fill: parent
                        radius: 9
                        color: slot.owned
                               ? (slot.hovered ? "#1A2537" : "#151D2B")
                               : "#0E1520"
                        border.width: 1
                        border.color: slot.owned
                                      ? (slot.hovered ? "#50617A" : "#2B3A50")
                                      : "#192331"

                        Behavior on color {
                            ColorAnimation { duration: 180; easing.type: Easing.OutCubic }
                        }
                        Behavior on border.color {
                            ColorAnimation { duration: 180; easing.type: Easing.OutCubic }
                        }
                    }

                    // A quiet top-edge highlight, not a card glow.
                    Rectangle {
                        anchors.left: plate.left
                        anchors.right: plate.right
                        anchors.top: plate.top
                        height: 1
                        radius: 1
                        color: slot.owned ? "#36445A" : "#1C2737"
                        opacity: slot.owned ? 0.72 : 0.55
                    }

                    Image {
                        id: starImage
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.top: parent.top
                        anchors.topMargin: 8
                        width: 124
                        height: 124
                        source: slot.owned
                                ? (slot.thumbError ? KStars.model.plainAssetForColor(slot.color)
                                                   : slot.thumbnail)
                                : ""
                        fillMode: Image.PreserveAspectFit
                        smooth: true
                        asynchronous: true
                        visible: slot.owned
                        scale: slot.hovered ? 1.035 : 1.0
                        y: slot.hovered ? -3 : 0

                        onStatusChanged: {
                            if (status === Image.Error && !slot.thumbError)
                                slot.thumbError = true
                        }
                        Behavior on scale {
                            NumberAnimation { duration: 190; easing.type: Easing.OutCubic }
                        }
                        Behavior on y {
                            NumberAnimation { duration: 190; easing.type: Easing.OutCubic }
                        }
                    }

                    Text {
                        anchors.centerIn: parent
                        anchors.verticalCenterOffset: -8
                        text: "★"
                        color: "#202C3D"
                        font.pixelSize: 76
                        visible: !slot.owned
                    }

                    Text {
                        anchors.horizontalCenter: parent.horizontalCenter
                        anchors.bottom: parent.bottom
                        anchors.bottomMargin: 10
                        text: slot.owned && slot.count > 1 ? "X" + slot.count : ""
                        color: "#C9B47A"
                        font.pixelSize: 15
                        font.weight: Font.DemiBold
                        visible: text.length > 0
                    }

                    MouseArea {
                        anchors.fill: parent
                        hoverEnabled: true
                        acceptedButtons: Qt.NoButton
                        onEntered: slot.hovered = true
                        onExited: slot.hovered = false
                    }
                }
            }
        }
    }

    // Deliberately small, but with a generous hit target.
    Item {
        id: closeButton
        x: 22
        y: 18
        width: 52
        height: 52
        z: 20

        Rectangle {
            anchors.centerIn: parent
            width: 38
            height: 38
            radius: 8
            color: closeArea.pressed ? "#6B2630"
                   : closeArea.containsMouse ? "#59242D" : "#3A1B22"
            border.width: 1
            border.color: closeArea.containsMouse ? "#B65361" : "#7C3541"
            opacity: closeArea.containsMouse ? 0.98 : 0.86

            Behavior on color {
                ColorAnimation { duration: 160 }
            }
        }

        // Two thin bars keep the X crisp at every DPI.
        Rectangle {
            anchors.centerIn: parent
            width: 16
            height: 1.5
            radius: 1
            color: closeArea.containsMouse ? "#FF8B96" : "#D86B76"
            rotation: 45
        }
        Rectangle {
            anchors.centerIn: parent
            width: 16
            height: 1.5
            radius: 1
            color: closeArea.containsMouse ? "#FF8B96" : "#D86B76"
            rotation: -45
        }

        MouseArea {
            id: closeArea
            anchors.fill: parent
            hoverEnabled: true
            cursorShape: Qt.PointingHandCursor
            onClicked: root.close()
        }
    }

    NumberAnimation {
        id: enterAnimation
        target: root
        property: "opacity"
        from: 0
        to: 1
        duration: 380
        easing.type: Easing.OutCubic
    }

    SequentialAnimation {
        id: exitAnimation
        NumberAnimation {
            target: root
            property: "opacity"
            to: 0
            duration: 210
            easing.type: Easing.InCubic
        }
        ScriptAction { script: root.closed() }
    }
}

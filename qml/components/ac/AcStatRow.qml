import QtQuick

// One of the four settlement rows.  Only the number animates; the label and
// unit are static, so changing digit widths cannot move the row.
Item {
    id: row

    property string labelText: ""
    property real targetValue: 0
    property string unitText: ""
    property bool available: false
    property bool play: false
    property int startDelay: 0
    property int animationDuration: 650

    property real displayValue: 0
    implicitHeight: 42
    implicitWidth: 280

    function restartCount() {
        countAnimation.stop()
        displayValue = 0
        if (play && available)
            countAnimation.restart()
    }

    onPlayChanged: {
        if (play)
            restartCount()
        else
            countAnimation.stop()
    }
    onAvailableChanged: {
        if (play && available)
            restartCount()
    }
    onTargetValueChanged: {
        if (play && available)
            restartCount()
    }

    Text {
        id: label
        anchors.verticalCenter: parent.verticalCenter
        width: 66
        text: row.labelText
        color: "#64748B"
        font.pixelSize: 17
        font.family: Qt.application.font.family
        horizontalAlignment: Text.AlignLeft
    }

    Text {
        anchors.verticalCenter: parent.verticalCenter
        x: 72
        text: row.available
              ? Math.round(row.displayValue) + row.unitText
              : "—"
        color: "#1F2937"
        font.pixelSize: 25
        font.family: Qt.application.font.family
        font.weight: Font.DemiBold
    }

    SequentialAnimation {
        id: countAnimation
        PauseAnimation { duration: row.startDelay }
        NumberAnimation {
            target: row
            property: "displayValue"
            from: 0
            to: row.targetValue
            duration: row.animationDuration
            easing.type: Easing.OutCubic
        }
        ScriptAction { script: row.displayValue = row.targetValue }
    }
}

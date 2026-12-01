import QtQuick

// One measurement: a label, a big value, a detail line, and a sparkline.
Rectangle {
    id: tile

    property string label
    property string value
    property string detail
    property var history: []
    property real maximum: 100
    property real level: -1
    // Turns the bar red, e.g. when a disk is nearly full.
    property bool warning: false

    color: "#1c1c22"
    radius: Math.min(6, theme.radius)

    Text {
        id: labelText
        anchors { left: parent.left; top: parent.top; leftMargin: 12; topMargin: 8 }
        text: tile.label
        color: "#8a8a93"
        font.pixelSize: 11
        font.weight: Font.DemiBold
    }
    Text {
        id: valueText
        anchors { left: parent.left; top: labelText.bottom; leftMargin: 12; topMargin: 2 }
        text: tile.value
        color: "#f2f2f2"
        font.pixelSize: 20
        font.weight: Font.Medium
    }
    Text {
        anchors { left: parent.left; right: parent.right; top: valueText.bottom; leftMargin: 12; rightMargin: 8 }
        text: tile.detail
        color: "#6f6f78"
        font.pixelSize: 11
        elide: Text.ElideRight
    }

    Sparkline {
        visible: tile.history.length > 1
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 1 }
        height: parent.height * 0.3
        values: tile.history
        maximum: tile.maximum
    }

    // A plain bar for values without a history worth drawing.
    Rectangle {
        visible: tile.level >= 0
        anchors { left: parent.left; right: parent.right; bottom: parent.bottom; margins: 12; bottomMargin: 9 }
        height: 4
        radius: Math.min(2, theme.radius)
        color: "#2a2a31"
        Rectangle {
            width: parent.width * Math.min(1, Math.max(0, tile.level))
            height: parent.height
            radius: parent.radius
            color: tile.warning ? "#ff6b6b" : theme.accent
            Behavior on width { NumberAnimation { duration: 400 } }
        }
    }
}

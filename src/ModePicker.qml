import QtQuick
import QtQuick.Layouts

// A row of equal choices, one of them active.
RowLayout {
    id: picker

    // [{ key, label, hint, keyHint }]
    property var options: []
    property string current
    property bool interactive: true
    signal picked(string key)

    spacing: 6

    Repeater {
        model: picker.options

        delegate: Rectangle {
            id: option
            required property var modelData
            readonly property bool active: modelData.key === picker.current

            Layout.fillWidth: true
            Layout.preferredWidth: 1
            Layout.preferredHeight: modelData.hint ? 56 : 38
            radius: Math.min(6, theme.radius)
            color: active ? theme.accent : area.containsMouse && picker.interactive ? "#23232a" : "#1c1c22"
            border.color: active ? theme.accent : "#2a2a31"
            opacity: picker.interactive ? 1 : 0.5
            Behavior on color { ColorAnimation { duration: 160 } }

            Column {
                anchors.centerIn: parent
                width: parent.width - 12
                spacing: 2

                Text {
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: option.modelData.label
                    color: option.active ? theme.accentForeground : "#ececec"
                    font.pixelSize: 13
                    font.weight: Font.DemiBold
                    elide: Text.ElideRight
                }
                Text {
                    visible: !!option.modelData.hint
                    width: parent.width
                    horizontalAlignment: Text.AlignHCenter
                    text: option.modelData.hint || ""
                    color: option.active ? theme.accentForeground : "#8a8a93"
                    opacity: option.active ? 0.8 : 1
                    font.pixelSize: 11
                    elide: Text.ElideRight
                }
            }

            MouseArea {
                id: area
                anchors.fill: parent
                hoverEnabled: true
                cursorShape: picker.interactive ? Qt.PointingHandCursor : Qt.ArrowCursor
                onClicked: if (picker.interactive) picker.picked(option.modelData.key)
            }
        }
    }
}

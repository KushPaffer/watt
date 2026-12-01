import QtQuick
import QtQuick.Layouts

// Every shortcut, shown with ? and closed with ?, Esc, or a click.
Rectangle {
    id: overlay
    signal close()

    color: "#cc0b0b0d"

    MouseArea { anchors.fill: parent; onClicked: overlay.close() }

    Rectangle {
        anchors.centerIn: parent
        width: 420
        height: list.implicitHeight + 64
        color: "#16161a"
        border.color: "#2a2a31"
        radius: theme.radius

        MouseArea { anchors.fill: parent }

        ColumnLayout {
            id: list
            anchors { left: parent.left; right: parent.right; top: parent.top; margins: 28 }
            spacing: 10

            Text {
                text: qsTr("Keyboard shortcuts")
                color: "#f2f2f2"
                font.pixelSize: 17
                font.weight: Font.DemiBold
                Layout.bottomMargin: 6
            }

            Repeater {
                model: [
                    { keys: "Space", what: qsTr("Switch between protecting the battery and a full charge") },
                    { keys: "F", what: qsTr("Fast charging") },
                    { keys: "+ / -", what: qsTr("Raise or lower the charge limit") },
                    { keys: "P", what: qsTr("Next power profile") },
                    { keys: "C", what: qsTr("Chart: charge level or power draw") },
                    { keys: "1 – 4", what: qsTr("Chart period: 1 h, 6 h, 24 h, 7 days") },
                    { keys: "?", what: qsTr("Show or hide shortcuts") },
                    { keys: "Q", what: qsTr("Quit") }
                ]
                delegate: RowLayout {
                    required property var modelData
                    Layout.fillWidth: true
                    spacing: 14
                    Rectangle {
                        Layout.preferredWidth: 64
                        Layout.preferredHeight: 26
                        radius: Math.min(4, theme.radius)
                        color: "#24242b"
                        border.color: "#33333b"
                        Text {
                            anchors.centerIn: parent
                            text: modelData.keys
                            color: theme.accent
                            font.pixelSize: 12
                            font.weight: Font.DemiBold
                        }
                    }
                    Text {
                        Layout.fillWidth: true
                        text: modelData.what
                        color: "#c8c8cf"
                        font.pixelSize: 13
                        wrapMode: Text.WordWrap
                    }
                }
            }
        }
    }
}

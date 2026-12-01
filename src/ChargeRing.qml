import QtQuick

// The battery level as a 270° ring, with a tick where charging stops.
Item {
    id: ring

    property real value: 0
    property int limit: 100
    property bool charging: false
    property bool held: false
    property color color: theme.accent
    property string label
    property real shown: value

    Behavior on shown { NumberAnimation { duration: 700; easing.type: Easing.OutCubic } }
    onShownChanged: canvas.requestPaint()
    onLimitChanged: canvas.requestPaint()
    onColorChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        anchors.fill: parent
        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const size = Math.min(width, height)
            const cx = width / 2, cy = height / 2, r = size / 2 - 14
            const start = 0.75 * Math.PI, sweep = 1.5 * Math.PI
            ctx.lineWidth = 14
            ctx.lineCap = theme.radius > 0 ? "round" : "butt"

            ctx.strokeStyle = "#24242b"
            ctx.beginPath()
            ctx.arc(cx, cy, r, start, start + sweep)
            ctx.stroke()

            if (ring.shown > 0) {
                ctx.strokeStyle = ring.color
                ctx.beginPath()
                ctx.arc(cx, cy, r, start, start + sweep * Math.min(100, ring.shown) / 100)
                ctx.stroke()
            }

            // The limit tick sits across the track, so it reads on both the
            // filled and the empty part.
            if (ring.limit < 100) {
                const a = start + sweep * ring.limit / 100
                ctx.lineCap = "butt"
                ctx.lineWidth = 3
                ctx.strokeStyle = "#f2f2f2"
                ctx.beginPath()
                ctx.moveTo(cx + Math.cos(a) * (r - 11), cy + Math.sin(a) * (r - 11))
                ctx.lineTo(cx + Math.cos(a) * (r + 11), cy + Math.sin(a) * (r + 11))
                ctx.stroke()
            }
        }
    }

    Column {
        anchors.centerIn: parent
        anchors.verticalCenterOffset: -4
        spacing: 2
        // Shrinks with the ring when the card is short (Dell's extra modes).
        scale: Math.min(1, Math.min(ring.width, ring.height) / 180)

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 4
            Text {
                id: percentText
                text: Math.round(ring.value).toLocaleString(Qt.locale(), 'f', 0) + (translator.language, "")
                color: "#f2f2f2"
                font.pixelSize: 58
                font.weight: Font.Light
            }
            Text {
                text: "%"
                color: "#8a8a93"
                font.pixelSize: 22
                anchors.baseline: percentText.baseline
            }
        }

        Row {
            anchors.horizontalCenter: parent.horizontalCenter
            spacing: 6
            Bolt {
                visible: ring.charging
                width: 9; height: 14
                color: ring.color
                anchors.verticalCenter: parent.verticalCenter
                SequentialAnimation on opacity {
                    running: ring.charging
                    loops: Animation.Infinite
                    NumberAnimation { to: 0.35; duration: 900; easing.type: Easing.InOutSine }
                    NumberAnimation { to: 1; duration: 900; easing.type: Easing.InOutSine }
                }
            }
            Text {
                text: ring.label
                color: ring.charging || ring.held ? ring.color : "#a6a6ae"
                font.pixelSize: 13
                font.weight: Font.DemiBold
            }
        }
    }
}

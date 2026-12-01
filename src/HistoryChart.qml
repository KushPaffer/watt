import QtQuick

// A time chart of UPower's history: an area under the line, a band along the
// bottom where the laptop was charging, and a readout under the pointer.
Item {
    id: chart

    // [{ t: ms since epoch, v, s: 1 charging / 2 discharging }]
    property var points: []
    property int span: 86400
    property real yMax: 100
    property string unit: "%"
    property int decimals: 0
    property int limit: 0
    property color color: theme.accent
    property real now: Date.now()
    property real hoverX: -1

    readonly property real plotLeft: 40
    readonly property real plotBottom: 22
    readonly property real ceiling: Math.max(yMax, 1)

    onPointsChanged: { now = Date.now(); canvas.requestPaint() }
    onSpanChanged: canvas.requestPaint()
    onLimitChanged: canvas.requestPaint()
    onColorChanged: canvas.requestPaint()
    onHoverXChanged: canvas.requestPaint()

    function rgba(c, a) {
        return "rgba(" + Math.round(c.r * 255) + "," + Math.round(c.g * 255) + "," + Math.round(c.b * 255) + "," + a + ")"
    }
    function xFor(t, w) { return (t - (now - span * 1000)) / (span * 1000) * w }
    function yFor(v, h) { return h - Math.min(v, ceiling) / ceiling * h }
    function visiblePoints() {
        const from = now - span * 1000
        const list = []
        for (let i = 0; i < points.length; ++i) {
            // Keep the one point before the window, so the line enters from the edge.
            if (points[i].t >= from || (i + 1 < points.length && points[i + 1].t >= from))
                list.push(points[i])
        }
        return list
    }
    function nearest(x) {
        const list = visiblePoints()
        const w = canvas.width
        let best = null, distance = 1e9
        for (const p of list) {
            const d = Math.abs(xFor(p.t, w) - x)
            if (d < distance) { distance = d; best = p }
        }
        return distance < 40 ? best : null
    }
    function timeLabel(t) {
        const d = new Date(t)
        const locale = Qt.locale()
        return span > 2 * 86400 ? locale.toString(d, "ddd HH:mm") : locale.toString(d, "HH:mm")
    }

    Canvas {
        id: canvas
        anchors { fill: parent; leftMargin: chart.plotLeft; bottomMargin: chart.plotBottom; topMargin: 6; rightMargin: 4 }

        onPaint: {
            const ctx = getContext("2d")
            ctx.reset()
            const w = width, h = height

            ctx.strokeStyle = "#202027"
            ctx.lineWidth = 1
            for (let i = 0; i <= 4; ++i) {
                const y = Math.round(h * i / 4) + 0.5
                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke()
            }

            if (chart.limit > 0 && chart.limit < chart.ceiling) {
                const y = Math.round(chart.yFor(chart.limit, h)) + 0.5
                ctx.setLineDash([4, 4])
                ctx.strokeStyle = chart.rgba(chart.color, 0.7)
                ctx.beginPath(); ctx.moveTo(0, y); ctx.lineTo(w, y); ctx.stroke()
                ctx.setLineDash([])
            }

            const list = chart.visiblePoints()
            if (list.length < 2)
                return

            // Charging periods as a band along the bottom.
            ctx.fillStyle = chart.rgba(chart.color, 0.9)
            for (let i = 0; i + 1 < list.length; ++i) {
                if (list[i].s !== 1)
                    continue
                const x0 = Math.max(0, chart.xFor(list[i].t, w)), x1 = chart.xFor(list[i + 1].t, w)
                ctx.fillRect(x0, h - 3, Math.max(1, x1 - x0), 3)
            }

            const gradient = ctx.createLinearGradient(0, 0, 0, h)
            gradient.addColorStop(0, chart.rgba(chart.color, 0.32))
            gradient.addColorStop(1, chart.rgba(chart.color, 0.02))

            ctx.beginPath()
            ctx.moveTo(Math.max(0, chart.xFor(list[0].t, w)), h)
            for (const p of list)
                ctx.lineTo(Math.max(0, chart.xFor(p.t, w)), chart.yFor(p.v, h))
            ctx.lineTo(Math.min(w, chart.xFor(list[list.length - 1].t, w)), h)
            ctx.closePath()
            ctx.fillStyle = gradient
            ctx.fill()

            ctx.beginPath()
            for (let i = 0; i < list.length; ++i) {
                const x = Math.max(0, chart.xFor(list[i].t, w)), y = chart.yFor(list[i].v, h)
                if (i === 0) ctx.moveTo(x, y); else ctx.lineTo(x, y)
            }
            ctx.strokeStyle = chart.color
            ctx.lineWidth = 2
            ctx.lineJoin = "round"
            ctx.stroke()

            const hovered = chart.hoverX >= 0 ? chart.nearest(chart.hoverX) : null
            if (hovered) {
                const x = chart.xFor(hovered.t, w), y = chart.yFor(hovered.v, h)
                ctx.strokeStyle = "#3a3a44"
                ctx.lineWidth = 1
                ctx.beginPath(); ctx.moveTo(Math.round(x) + 0.5, 0); ctx.lineTo(Math.round(x) + 0.5, h); ctx.stroke()
                ctx.fillStyle = chart.color
                ctx.beginPath(); ctx.arc(x, y, 4, 0, 2 * Math.PI); ctx.fill()
            }
        }

        HoverHandler {
            id: hover
            onPointChanged: chart.hoverX = hovered ? point.position.x : -1
            onHoveredChanged: if (!hovered) chart.hoverX = -1
        }
    }

    // Value axis
    Repeater {
        model: 5
        Text {
            required property int index
            x: 0
            width: chart.plotLeft - 8
            horizontalAlignment: Text.AlignRight
            y: canvas.y + canvas.height * index / 4 - height / 2
            text: (chart.ceiling * (4 - index) / 4).toLocaleString(Qt.locale(), 'f', 0) + (translator.language, "")
            color: "#5d5d66"
            font.pixelSize: 10
        }
    }

    // Time axis
    Repeater {
        model: 5
        Text {
            required property int index
            readonly property real at: chart.now - chart.span * 1000 * (4 - index) / 4
            x: canvas.x + canvas.width * index / 4 - (index === 0 ? 0 : index === 4 ? width : width / 2)
            y: canvas.y + canvas.height + 6
            text: index === 4 ? qsTr("now") : chart.timeLabel(at) + (translator.language, "")
            color: "#5d5d66"
            font.pixelSize: 10
        }
    }

    // Readout for the point under the pointer.
    Rectangle {
        readonly property var point: chart.hoverX >= 0 ? chart.nearest(chart.hoverX) : null
        visible: point !== null
        color: "#24242b"
        border.color: "#33333b"
        radius: Math.min(4, theme.radius)
        width: readout.implicitWidth + 16
        height: readout.implicitHeight + 10
        x: point ? Math.min(Math.max(canvas.x + chart.xFor(point.t, canvas.width) - width / 2, canvas.x), canvas.x + canvas.width - width) : 0
        y: canvas.y + 4
        Text {
            id: readout
            anchors.centerIn: parent
            color: "#ececec"
            font.pixelSize: 11
            text: parent.point
                  ? parent.point.v.toLocaleString(Qt.locale(), 'f', chart.decimals) + " " + chart.unit + "  ·  " + chart.timeLabel(parent.point.t)
                    + (parent.point.s === 1 ? "  ·  " + qsTr("charging") : "")
                  : ""
        }
    }

    Text {
        anchors.centerIn: canvas
        visible: chart.visiblePoints().length < 2
        text: qsTr("No history for this period yet")
        color: "#5d5d66"
        font.pixelSize: 13
    }
}

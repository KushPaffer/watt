import QtQuick

// A lightning bolt, drawn so it doesn't depend on an icon font.
Canvas {
    id: bolt
    property color color: theme.accent
    onColorChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        const w = width, h = height
        ctx.fillStyle = bolt.color
        ctx.beginPath()
        ctx.moveTo(w * 0.62, 0)
        ctx.lineTo(0, h * 0.58)
        ctx.lineTo(w * 0.45, h * 0.58)
        ctx.lineTo(w * 0.32, h)
        ctx.lineTo(w, h * 0.4)
        ctx.lineTo(w * 0.55, h * 0.4)
        ctx.closePath()
        ctx.fill()
    }
}

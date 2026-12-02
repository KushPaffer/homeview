import QtQuick

// A house with a window: the app's mark, drawn so it takes any color. The
// window is cut out, so it shows whatever is behind.
Canvas {
    id: icon
    property color color: "#f2f2f2"
    onColorChanged: requestPaint()
    onWidthChanged: requestPaint()
    onPaint: {
        const ctx = getContext("2d")
        ctx.reset()
        ctx.scale(width / 16, height / 16)
        ctx.fillStyle = icon.color
        ctx.beginPath()
        ctx.moveTo(8, 0.8)
        ctx.lineTo(15.4, 7.4)
        ctx.lineTo(13.6, 7.4)
        ctx.lineTo(13.6, 15)
        ctx.lineTo(2.4, 15)
        ctx.lineTo(2.4, 7.4)
        ctx.lineTo(0.6, 7.4)
        ctx.closePath()
        ctx.fill()
        ctx.globalCompositeOperation = "destination-out"
        ctx.fillRect(6.3, 8.4, 3.4, 3.4)
        ctx.globalCompositeOperation = "source-over"
    }
}

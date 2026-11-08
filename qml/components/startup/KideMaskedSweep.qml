import QtQuick
import QtQuick.Window

// One reusable native Canvas mask.  The Canvas is authored at device-pixel
// resolution, then scaled back to the logical logo size.  This prevents the
// CPU Canvas texture from being stretched by the compositor on high-DPI
// Windows displays while keeping the original mask artwork and timing.
Item {
    id: maskLayer
    required property url maskSource
    property real progress: 0.0      // 0..1, left-to-right illumination
    property bool glow: false
    readonly property real renderScale: Math.max(1, Screen.devicePixelRatio)

    onProgressChanged: canvas.requestPaint()

    Canvas {
        id: canvas
        width: Math.max(1, maskLayer.width * maskLayer.renderScale)
        height: Math.max(1, maskLayer.height * maskLayer.renderScale)
        scale: 1 / maskLayer.renderScale
        transformOrigin: Item.TopLeft
        renderTarget: Canvas.Image
        renderStrategy: Canvas.Cooperative
        antialiasing: true

        onWidthChanged: requestPaint()
        onHeightChanged: requestPaint()
        onImageLoaded: requestPaint()
        Component.onCompleted: loadImage(maskLayer.maskSource)

        onPaint: {
            var ctx = getContext("2d")
            ctx.clearRect(0, 0, width, height)
            if (width <= 0 || height <= 0 || !isImageLoaded(maskLayer.maskSource))
                return

            // Image is 1254x1254, scaled to this device-resolution Canvas.
            ctx.save()
            ctx.imageSmoothingEnabled = true
            ctx.globalCompositeOperation = "source-over"
            ctx.drawImage(maskLayer.maskSource, 0, 0, width, height)
            ctx.globalCompositeOperation = "source-in"

            // The light head begins offscreen to the left, and ends offscreen right.
            var head = (-0.14 + maskLayer.progress * 1.28) * width
            var left, right, gradient
            if (maskLayer.glow) {
                // Narrow halo traveling *only* on the white K contour.
                left = head - width * 0.100
                right = head + width * 0.100
                gradient = ctx.createLinearGradient(left, 0, right, 0)
                gradient.addColorStop(0.00, "rgba(255,255,255,0)")
                gradient.addColorStop(0.30, "rgba(255,255,255,0.18)")
                gradient.addColorStop(0.50, "rgba(255,255,255,0.78)")
                gradient.addColorStop(0.70, "rgba(255,255,255,0.18)")
                gradient.addColorStop(1.00, "rgba(255,255,255,0)")
            } else {
                // Behind the moving highlight, the K remains fully illuminated.
                left = head - width * 0.160
                right = head + width * 0.030
                gradient = ctx.createLinearGradient(left, 0, right, 0)
                gradient.addColorStop(0.00, "rgba(255,255,255,1)")
                gradient.addColorStop(0.55, "rgba(255,255,255,1)")
                gradient.addColorStop(0.82, "rgba(255,255,255,0.36)")
                gradient.addColorStop(1.00, "rgba(255,255,255,0)")
            }
            ctx.fillStyle = gradient
            ctx.fillRect(0, 0, width, height)
            ctx.restore()
        }
    }
}

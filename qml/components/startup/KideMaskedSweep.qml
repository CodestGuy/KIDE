import QtQuick
import QtQuick.Window

// One reusable native Canvas mask.  The Canvas is authored at device-pixel
// resolution, then scaled back to the logical logo size.  This prevents the
// CPU Canvas texture from being stretched by the compositor on high-DPI
// Windows displays while keeping the original mask artwork and timing.
//
// Colours are parameters so the same mask can be lit in the deep-sea palette
// (pale bioluminescent teal) instead of plain white.
Item {
    id: maskLayer
    required property url maskSource
    property real progress: 0.0      // 0..1, left-to-right illumination
    property bool glow: false
    // Fully illuminated colour (the solid K contour) and the travelling
    // beam / halo colour.
    property color coreColor: "#FFFFFF"
    property color haloColor: "#FFFFFF"
    readonly property real renderScale: Math.max(1, Screen.devicePixelRatio)

    onProgressChanged: canvas.requestPaint()
    onCoreColorChanged: canvas.requestPaint()
    onHaloColorChanged: canvas.requestPaint()

    function rgba(color, alpha) {
        return Qt.rgba(color.r, color.g, color.b, alpha)
    }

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
                gradient.addColorStop(0.00, maskLayer.rgba(maskLayer.haloColor, 0))
                gradient.addColorStop(0.30, maskLayer.rgba(maskLayer.haloColor, 0.20))
                gradient.addColorStop(0.50, maskLayer.rgba(maskLayer.haloColor, 0.85))
                gradient.addColorStop(0.70, maskLayer.rgba(maskLayer.haloColor, 0.20))
                gradient.addColorStop(1.00, maskLayer.rgba(maskLayer.haloColor, 0))
            } else {
                // Behind the moving highlight, the K stays fully illuminated.
                // The leading edge is a colder blade than the body.
                left = head - width * 0.160
                right = head + width * 0.030
                gradient = ctx.createLinearGradient(left, 0, right, 0)
                gradient.addColorStop(0.00, maskLayer.rgba(maskLayer.coreColor, 1))
                gradient.addColorStop(0.55, maskLayer.rgba(maskLayer.coreColor, 1))
                gradient.addColorStop(0.82, maskLayer.rgba(maskLayer.haloColor, 0.45))
                gradient.addColorStop(1.00, maskLayer.rgba(maskLayer.haloColor, 0))
            }
            ctx.fillStyle = gradient
            ctx.fillRect(0, 0, width, height)
            ctx.restore()
        }
    }
}

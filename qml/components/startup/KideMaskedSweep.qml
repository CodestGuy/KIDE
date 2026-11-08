import QtQuick

// One reusable native Canvas mask. Mask asset remains a transparent white K (or its blurred halo).
// No GIF/video frames, no third-party graphical effects module, and no shader compilation.
Canvas {
    id: maskLayer
    required property url maskSource
    property real progress: 0.0      // 0..1, left-to-right illumination
    property bool glow: false

    renderTarget: Canvas.Image
    renderStrategy: Canvas.Cooperative
    antialiasing: true

    onProgressChanged: requestPaint()
    onWidthChanged: requestPaint()
    onHeightChanged: requestPaint()
    onImageLoaded: requestPaint()
    Component.onCompleted: loadImage(maskSource)

    onPaint: {
        var ctx = getContext("2d")
        ctx.clearRect(0, 0, width, height)
        if (width <= 0 || height <= 0 || !isImageLoaded(maskSource))
            return

        // Image is 1254x1254, scaled to this square Canvas.
        ctx.save()
        ctx.globalCompositeOperation = "source-over"
        ctx.drawImage(maskSource, 0, 0, width, height)
        ctx.globalCompositeOperation = "source-in"

        // The light head begins offscreen to the left, and ends offscreen right.
        var head = (-0.14 + progress * 1.28) * width
        var left, right, gradient
        if (glow) {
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

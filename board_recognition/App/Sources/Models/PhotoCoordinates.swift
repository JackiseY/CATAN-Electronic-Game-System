import Foundation
import CoreGraphics

/// One coordinate space for the displayed photograph, taps, and corner markers.
struct PhotoCoordinates {
    let imageRect: CGRect
    init(image: CGSize, canvas: CGSize) {
        guard image.width > 0, image.height > 0, canvas.width > 0, canvas.height > 0 else {
            imageRect = .zero; return
        }
        let scale = min(canvas.width / image.width, canvas.height / image.height)
        let size = CGSize(width: image.width * scale, height: image.height * scale)
        imageRect = CGRect(x: (canvas.width - size.width) / 2, y: (canvas.height - size.height) / 2,
                           width: size.width, height: size.height)
    }
    func normalizedPoint(_ point: CGPoint) -> CGPoint? {
        guard imageRect.width > 0, imageRect.height > 0,
              point.x >= imageRect.minX, point.x <= imageRect.maxX,
              point.y >= imageRect.minY, point.y <= imageRect.maxY else { return nil }
        return CGPoint(x: (point.x - imageRect.minX) / imageRect.width,
                       y: (point.y - imageRect.minY) / imageRect.height)
    }
    func displayPoint(_ point: CGPoint) -> CGPoint {
        CGPoint(x: imageRect.minX + point.x * imageRect.width, y: imageRect.minY + point.y * imageRect.height)
    }
}

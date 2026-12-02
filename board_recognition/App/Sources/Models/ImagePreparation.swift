import Foundation
import ImageIO
import UniformTypeIdentifiers

enum ImagePreparation {
    // Apply EXIF orientation and bound image dimensions before native pixel processing.
    static func normalized(_ data: Data) throws -> Data {
        guard data.count <= 64 * 1024 * 1024,
              let source = CGImageSourceCreateWithData(data as CFData, nil),
              let image = CGImageSourceCreateThumbnailAtIndex(source, 0, [
                kCGImageSourceCreateThumbnailFromImageAlways: true,
                kCGImageSourceCreateThumbnailWithTransform: true,
                kCGImageSourceThumbnailMaxPixelSize: 4096,
                kCGImageSourceShouldCacheImmediately: true
              ] as CFDictionary) else { throw BoardError.invalid("Choose a supported image smaller than 64 MiB.") }
        // Keep already upright, bounded JPEGs byte-for-byte to avoid changing glyph scores through recompression.
        if let type = CGImageSourceGetType(source), type as String == UTType.jpeg.identifier,
           let properties = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
           let width = properties[kCGImagePropertyPixelWidth] as? NSNumber,
           let height = properties[kCGImagePropertyPixelHeight] as? NSNumber,
           max(width.intValue, height.intValue) <= 4096,
           (properties[kCGImagePropertyOrientation] as? NSNumber)?.intValue ?? 1 == 1 {
            return data
        }
        let output = NSMutableData()
        guard let destination = CGImageDestinationCreateWithData(output, UTType.jpeg.identifier as CFString, 1, nil) else {
            throw BoardError.invalid("Could not prepare the image.")
        }
        CGImageDestinationAddImage(destination, image, [kCGImageDestinationLossyCompressionQuality: 0.98] as CFDictionary)
        guard CGImageDestinationFinalize(destination) else { throw BoardError.invalid("Image preparation failed.") }
        return output as Data
    }
    // Separate cloud copy: preserve the full board and ports, strip metadata,
    // and bound transfer size without changing the Traditional CV input.
    static func cloudJPEG(_ data: Data) throws -> Data {
        guard let source = CGImageSourceCreateWithData(data as CFData, nil), CGImageSourceGetCount(source) > 0 else {
            throw BoardError.invalid("Could not read the calibrated board image.")
        }
        for dimension in [2200, 2000, 1800, 1600] {
            guard let image = CGImageSourceCreateThumbnailAtIndex(source, 0, [
                kCGImageSourceCreateThumbnailFromImageAlways: true,
                kCGImageSourceCreateThumbnailWithTransform: true,
                kCGImageSourceThumbnailMaxPixelSize: dimension
            ] as CFDictionary) else { throw BoardError.invalid("Could not resize the calibrated board.") }
            for quality in [0.90, 0.84, 0.78] {
                let output = NSMutableData()
                guard let destination = CGImageDestinationCreateWithData(output, UTType.jpeg.identifier as CFString, 1, nil) else {
                    throw BoardError.invalid("Could not compress the calibrated board.")
                }
                CGImageDestinationAddImage(destination, image, [kCGImageDestinationLossyCompressionQuality: quality] as CFDictionary)
                if CGImageDestinationFinalize(destination), output.length <= 1500 * 1024 { return output as Data }
            }
        }
        throw BoardError.invalid("The calibrated photo is too large to upload clearly. Choose another photo.")
    }
}

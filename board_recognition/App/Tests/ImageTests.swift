import Foundation
import ImageIO
@main struct ImageTests {
    static func main() throws {
        let original=try Data(contentsOf:URL(fileURLWithPath:"Resources/sample_board.jpeg"))
        guard try ImagePreparation.normalized(original)==original else { throw BoardError.invalid("Upright JPEG changed unnecessarily") }
        var rejected=false
        do { _=try ImagePreparation.normalized(Data("not an image".utf8)) } catch { rejected=true }
        guard rejected else { throw BoardError.invalid("Invalid image was accepted") }
        let oriented=try ImagePreparation.normalized(Data(contentsOf:URL(fileURLWithPath:".build/orientation6.jpeg")))
        guard let source=CGImageSourceCreateWithData(oriented as CFData,nil),
              let properties=CGImageSourceCopyPropertiesAtIndex(source,0,nil) as? [CFString:Any],
              (properties[kCGImagePropertyPixelWidth] as? NSNumber)?.intValue==200,
              (properties[kCGImagePropertyPixelHeight] as? NSNumber)?.intValue==300 else {
            throw BoardError.invalid("EXIF orientation was not corrected")
        }
        let large=try ImagePreparation.normalized(Data(contentsOf:URL(fileURLWithPath:".build/large.png")))
        guard let source=CGImageSourceCreateWithData(large as CFData,nil),
              let properties=CGImageSourceCopyPropertiesAtIndex(source,0,nil) as? [CFString:Any],
              (properties[kCGImagePropertyPixelWidth] as? NSNumber)?.intValue==4096 else {
            throw BoardError.invalid("Large image was not downsampled")
        }
        let cloud = try ImagePreparation.cloudJPEG(large)
        guard let cloudSource = CGImageSourceCreateWithData(cloud as CFData, nil),
              let cloudProperties = CGImageSourceCopyPropertiesAtIndex(cloudSource, 0, nil) as? [CFString: Any],
              (cloudProperties[kCGImagePropertyPixelWidth] as? NSNumber)?.intValue == 2200,
              cloud.count <= 1500 * 1024 else { throw BoardError.invalid("Cloud image dimensions or bytes exceeded the limit") }
        do { _ = try ImagePreparation.cloudJPEG(Data("invalid".utf8)); throw BoardError.invalid("Invalid cloud image accepted") }
        catch { guard error.localizedDescription == "Could not read the calibrated board image." else { throw error } }
        print("Passed cloud image size, dimensions and invalid input checks.")
        print("Passed JPEG preservation, invalid-image rejection, EXIF rotation, and 4096-pixel downsampling checks.")
    }
}

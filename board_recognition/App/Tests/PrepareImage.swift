import Foundation
@main struct PrepareImage {
    static func main() throws {
        guard CommandLine.arguments.count == 3 else { throw BoardError.invalid("Usage: prepare_image INPUT OUTPUT") }
        let input = URL(fileURLWithPath:CommandLine.arguments[1])
        let output = URL(fileURLWithPath:CommandLine.arguments[2])
        try ImagePreparation.normalized(Data(contentsOf:input)).write(to:output)
    }
}

import Foundation

/// An immutable snapshot of the confirmed revision, shared as a real JSON file.
struct ConfirmedBoardExport: Identifiable {
    let id = UUID()
    let data: Data
    let revision: Int
    var text: String { String(decoding: data, as: UTF8.self) }
    init(session: BoardSession) throws {
        let object = try JSONSerialization.jsonObject(with: session.exportData())
        data = try JSONSerialization.data(withJSONObject: object, options: [.prettyPrinted, .sortedKeys, .withoutEscapingSlashes])
        guard data.count <= 8192 else { throw BoardError.invalid("Configuration exceeds the 8 KiB payload limit.") }
        revision = session.revision
    }
    static func filename(_ input: String) throws -> String {
        var stem = input.trimmingCharacters(in: .whitespacesAndNewlines)
        if stem.lowercased().hasSuffix(".json") { stem = String(stem.dropLast(5)) }
        stem = stem.trimmingCharacters(in: .whitespacesAndNewlines)
        let forbidden = CharacterSet(charactersIn: "/\\:*?\"<>|").union(.controlCharacters)
        guard !stem.isEmpty, !stem.hasPrefix("."), stem.count <= 60, stem.utf8.count <= 180,
              stem.rangeOfCharacter(from: forbidden) == nil else {
            throw BoardError.invalid("Use a name of up to 60 characters, without a leading dot, slashes, or special filename characters.")
        }
        return stem + ".json"
    }
    func write(named input: String, directory: URL = FileManager.default.temporaryDirectory.appendingPathComponent("CatanExports", isDirectory: true)) throws -> URL {
        let name = try Self.filename(input)
        // A unique folder preserves previously shared revisions and avoids collisions.
        let folder = directory.appendingPathComponent(UUID().uuidString, isDirectory: true)
        try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let url = folder.appendingPathComponent(name, isDirectory: false)
        try data.write(to: url, options: .atomic)
        return url
    }
}

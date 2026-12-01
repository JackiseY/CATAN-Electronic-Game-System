import Foundation

struct CVAssets: Codable, Sendable {
    var source = Data()
    var warped = Data()
    var overlay = Data()
    var sampling = Data()
}
struct SavedDraft: Codable, Sendable { var session: BoardSession; var assets: CVAssets }

actor DraftStorage {
    let filename: String
    init(filename: String = "draft.json", directory: URL? = nil) { self.filename = filename; self.directory = directory }
    private var lastGeneration = 0
    private let directory: URL?
    private var url: URL {
        get throws {
            let folder = try directory ?? FileManager.default.url(for: .applicationSupportDirectory, in: .userDomainMask,
                                                     appropriateFor: nil, create: true).appendingPathComponent("BoardRecognition", isDirectory: true)
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            return folder.appendingPathComponent(filename)
        }
    }
    func load() throws -> SavedDraft? {
        let file = try url
        guard FileManager.default.fileExists(atPath: file.path) else { return nil }
        let saved = try JSONDecoder().decode(SavedDraft.self, from: Data(contentsOf: file))
        guard saved.session.draft.tiles.count == 19,
              Set(saved.session.draft.tiles.map(\.id)) == Set(BoardSession.ids) else {
            throw BoardError.invalid("The saved draft is invalid. Import a photo to start a new board.")
        }
        _ = try BoardSession(prediction: saved.session.prediction, json: saved.session.rawPredictionJSON)
        return saved
    }
    // Advance the generation even if deletion fails, so queued older writes cannot
    // resurrect a board invalidated by a new photo or failed calibration.
    func clear(generation: Int) throws {
        guard generation >= lastGeneration else { return }
        lastGeneration = generation
        let file = try url
        if FileManager.default.fileExists(atPath: file.path) {
            try FileManager.default.removeItem(at: file)
        }
    }
    func save(_ value: SavedDraft, generation: Int) throws {
        guard generation >= lastGeneration else { return }
        let data = try JSONEncoder().encode(value)
        try data.write(to: url, options: .atomic)
        lastGeneration = generation
    }
}

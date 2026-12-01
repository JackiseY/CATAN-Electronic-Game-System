import Foundation

enum Terrain: String, Codable, CaseIterable, Identifiable, Sendable {
    case forest, pasture, fields, hills, mountains, desert
    var id: String { rawValue }
    var title: String { rawValue.capitalized }
}

struct Prediction: Codable, Identifiable, Sendable {
    let tileID: String
    let row: Int
    let col: Int
    let terrain: Terrain?
    let number: Int?
    let candidateNumber: Int?
    let numberStatus: String
    let terrainScore: Double
    let numberScore: Double
    let possibleOcclusion: Bool
    var id: String { tileID }
    enum CodingKeys: String, CodingKey {
        case tileID = "tile_id", row, col, terrain, number
        case candidateNumber = "candidate_number", numberStatus = "number_status"
        case terrainScore = "terrain_score", numberScore = "number_score"
        case possibleOcclusion = "possible_occlusion"
    }
}

struct Recognition: Codable, Sendable {
    let tiles: [Prediction]
    let calibrationMode: String
    let fitResidual: Double
    let warning: String
    let processingSeconds: Double
    enum CodingKeys: String, CodingKey {
        case tiles, warning
        case calibrationMode = "calibration_mode", fitResidual = "fit_residual"
        case processingSeconds = "processing_seconds"
    }
}

struct TileDraft: Codable, Identifiable, Equatable, Sendable {
    let id: String
    var terrain: Terrain?
    var number: Int?
    var reviewed = false
    var pips: Int { Self.pips(for: number) }
    var correctionIssue: String? {
        if terrain == .desert && number != nil {
            return "A Desert has no number. If this tile was misidentified, change Terrain; otherwise choose No number."
        }
        return nil
    }
    static let numbers = [2, 3, 4, 5, 6, 8, 9, 10, 11, 12]
    static func pips(for number: Int?) -> Int {
        guard let number, numbers.contains(number) else { return 0 }
        return 6 - abs(7 - number)
    }
}

struct DraftSnapshot: Codable, Equatable, Sendable {
    var tiles: [TileDraft]
    var robberTileID: String?
    var orientationConfirmed: Bool
}

struct BoardSession: Codable, Sendable {
    let boardID: UUID
    let prediction: Recognition
    let rawPredictionJSON: Data
    var draft: DraftSnapshot
    var revision = 1
    var confirmedRevision: Int?
    var history: [DraftSnapshot] = []
    static let rows = [3, 4, 5, 4, 3]
    static let ids = rows.enumerated().flatMap { r, count in (0..<count).map { "r\(r)c\($0)" } }

    init(prediction: Recognition, json: Data) throws {
        guard prediction.tiles.count == 19, Set(prediction.tiles.map(\.id)) == Set(Self.ids) else {
            throw BoardError.invalid("Recognition must contain 19 unique standard-board tile IDs.")
        }
        for p in prediction.tiles {
            guard Self.rows.indices.contains(p.row), (0..<Self.rows[p.row]).contains(p.col), p.id == "r\(p.row)c\(p.col)" else {
                throw BoardError.invalid("Recognition coordinates do not match tile IDs.")
            }
        }
        boardID = UUID(); self.prediction = prediction; rawPredictionJSON = json
        let byID = Dictionary(uniqueKeysWithValues: prediction.tiles.map { ($0.id, $0) })
        draft = DraftSnapshot(tiles: Self.ids.map {
            let p = byID[$0]!
            return TileDraft(id: p.id, terrain: p.terrain, number: p.number)
        }, robberTileID: Self.predictedRobber(prediction), orientationConfirmed: false)
    }

    // GeminiService maps the explicit robber_position to exactly one flagged
    // prediction. Native CV occlusion candidates are not Robber predictions.
    private static func predictedRobber(_ prediction: Recognition) -> String? {
        guard prediction.calibrationMode.hasPrefix("gemini_") else { return nil }
        let candidates = prediction.tiles.filter(\.possibleOcclusion)
        return candidates.count == 1 ? candidates[0].id : nil
    }

    func issuesForConfirmation(reviewAll: Bool = false) -> [String] {
        var candidate = self
        if reviewAll { for i in candidate.draft.tiles.indices { candidate.draft.tiles[i].reviewed = true } }
        return candidate.issues
    }

    var issues: [String] {
        var result: [String] = []
        guard draft.tiles.count == 19, Set(draft.tiles.map(\.id)) == Set(Self.ids) else {
            return ["The board must contain 19 unique standard tile IDs."]
        }
        if !draft.orientationConfirmed { result.append("Confirm the top row and physical orientation using the calibration overlay.") }
        if !Self.ids.contains(draft.robberTileID ?? "") { result.append("Select the Robber tile after checking the photograph.") }
        let unknownTerrain = draft.tiles.filter { $0.terrain == nil }.map(\.id)
        if !unknownTerrain.isEmpty { result.append("Terrain error: no selection for " + unknownTerrain.joined(separator: ", ") + ".") }
        let badNumbers = draft.tiles.filter { $0.terrain == .desert ? $0.number != nil : !TileDraft.numbers.contains($0.number ?? 0) }.map(\.id)
        if !badNumbers.isEmpty { result.append("Token error: check " + badNumbers.joined(separator: ", ") + ". Select a number, or No number for Desert.") }
        let unreviewed = draft.tiles.filter { !$0.reviewed }.count
        if unreviewed > 0 { result.append("Review \(unreviewed) remaining tile(s).") }
        let expectedTerrain: [Terrain: Int] = [.forest:4, .pasture:4, .fields:4, .hills:3, .mountains:3, .desert:1]
        let terrainCounts = Dictionary(draft.tiles.compactMap { $0.terrain }.map { ($0,1) }, uniquingKeysWith: +)
        let extraTerrain = Terrain.allCases.compactMap { terrain -> String? in
            let difference = terrainCounts[terrain, default: 0] - expectedTerrain[terrain, default: 0]
            return difference > 0 ? "\(terrain.title) ×\(difference)" : nil
        }
        let missingTerrain = Terrain.allCases.compactMap { terrain -> String? in
            let difference = expectedTerrain[terrain, default: 0] - terrainCounts[terrain, default: 0]
            return difference > 0 ? "\(terrain.title) ×\(difference)" : nil
        }
        if !extraTerrain.isEmpty || !missingTerrain.isEmpty {
            var message = "Terrain error"
            if !extraTerrain.isEmpty { message += "\nExtra: " + extraTerrain.joined(separator: ", ") }
            if !missingTerrain.isEmpty { message += "\nMissing: " + missingTerrain.joined(separator: ", ") }
            result.append(message)
        }
        let expectedNumbers = Dictionary(TileDraft.numbers.map { ($0, ($0 == 2 || $0 == 12) ? 1 : 2) }, uniquingKeysWith: +)
        let numberCounts = Dictionary(draft.tiles.compactMap(\.number).map { ($0,1) }, uniquingKeysWith: +)
        let allNumbers = Set(expectedNumbers.keys).union(numberCounts.keys).sorted()
        let extraNumbers = allNumbers.compactMap { number -> String? in
            let difference = numberCounts[number, default: 0] - expectedNumbers[number, default: 0]
            return difference > 0 ? "\(number) ×\(difference)" : nil
        }
        let missingNumbers = allNumbers.compactMap { number -> String? in
            let difference = expectedNumbers[number, default: 0] - numberCounts[number, default: 0]
            return difference > 0 ? "\(number) ×\(difference)" : nil
        }
        if !extraNumbers.isEmpty || !missingNumbers.isEmpty {
            var message = "Token error"
            if !extraNumbers.isEmpty { message += "\nExtra: " + extraNumbers.joined(separator: ", ") }
            if !missingNumbers.isEmpty { message += "\nMissing: " + missingNumbers.joined(separator: ", ") }
            result.append(message)
        }
        return result
    }

    var isConfirmed: Bool { confirmedRevision == revision && issues.isEmpty }
    mutating func change(_ update: (inout DraftSnapshot) -> Void) {
        var next = draft; update(&next)
        guard next != draft else { return }
        history.append(draft); history = Array(history.suffix(40))
        draft = next; revision += 1; confirmedRevision = nil
    }
    mutating func edit(_ tile: TileDraft, robber: Bool) {
        guard let i = draft.tiles.firstIndex(where: { $0.id == tile.id }) else { return }
        change { state in
            state.tiles[i] = tile
            if robber { state.robberTileID = tile.id }
            else if state.robberTileID == tile.id { state.robberTileID = nil }
        }
    }
    mutating func undo() {
        guard let previous = history.popLast() else { return }
        draft = previous; revision += 1; confirmedRevision = nil
    }
    mutating func reset() {
        let original = prediction
        change { state in
            state.tiles = Self.ids.compactMap { id in
                guard let p = original.tiles.first(where: { $0.id == id }) else { return nil }
                return TileDraft(id: id, terrain: p.terrain, number: p.number)
            }
            state.robberTileID = Self.predictedRobber(original); state.orientationConfirmed = false
        }
    }
    mutating func confirm(reviewAll: Bool = false) throws {
        let remaining = issuesForConfirmation(reviewAll: reviewAll)
        guard remaining.isEmpty else { throw BoardError.invalid(remaining.joined(separator: "\n")) }
        // The explicit confirmation tap attests review of the whole MLLM board.
        // Apply it only after validation succeeds, retaining Undo/revision rules.
        if reviewAll { change { state in for i in state.tiles.indices { state.tiles[i].reviewed = true } } }
        confirmedRevision = revision
    }
    func exportData() throws -> Data {
        guard isConfirmed, let robber = draft.robberTileID else { throw BoardError.invalid("Review and confirm this revision before export.") }
        let wire = BoardConfiguration(schema: "board_config_v1", boardID: boardID.uuidString, revision: revision,
            layout: "standard19", orientation: "user_anchor_v1", robberTileID: robber,
            tiles: draft.tiles.map { BoardConfiguration.Tile(id: $0.id, terrain: $0.terrain!, number: $0.number) })
        let encoder = JSONEncoder(); encoder.outputFormatting = [.sortedKeys]
        let data = try encoder.encode(wire)
        guard data.count <= 8192 else { throw BoardError.invalid("Configuration exceeds the 8 KiB payload limit.") }
        return data
    }
}

struct BoardConfiguration: Codable {
    struct Tile: Codable {
        let id: String
        let terrain: Terrain
        let number: Int?
        enum CodingKeys: String, CodingKey { case id, terrain, number }
        func encode(to encoder: Encoder) throws {
            var container = encoder.container(keyedBy: CodingKeys.self)
            try container.encode(id, forKey: .id); try container.encode(terrain, forKey: .terrain)
            if let number { try container.encode(number, forKey: .number) } else { try container.encodeNil(forKey: .number) }
        }
    }
    let schema: String
    let boardID: String
    let revision: Int
    let layout: String
    let orientation: String
    let robberTileID: String
    let tiles: [Tile]
    enum CodingKeys: String, CodingKey {
        case schema, revision, layout, orientation, tiles
        case boardID = "board_id", robberTileID = "robber_tile_id"
    }
}

enum BoardError: LocalizedError {
    case invalid(String)
    var errorDescription: String? { switch self { case .invalid(let text): text } }
}

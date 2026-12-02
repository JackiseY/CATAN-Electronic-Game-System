import Foundation

struct GeminiSettings: Decodable {
    var apiKey: String
    var model: String
    enum CodingKeys: String, CodingKey { case apiKey = "api_key", model }
    static func load() -> GeminiSettings {
        // Credentials are entered by the user and live only in this session.
        // Never load a developer key from an app-bundled JSON or environment file.
        GeminiSettings(apiKey: "", model: "gemini-3.5-flash-lite")
    }
}

struct GeminiBoard: Decodable {
    struct Hex: Decodable {
        let position: String
        let terrain: Terrain?
        let resource: String?
        let number: Int?
    }
    struct Port: Decodable {
        let position: String
        let ratio: Int?
        let resource: String?
    }
    let hexes: [Hex]
    let ports: [Port]
    let robberPosition: String?
    enum CodingKeys: String, CodingKey { case hexes, ports; case robberPosition = "robber_position" }

    static func nativeID(_ position: String) -> (String, Int, Int)? {
        for (r, count) in BoardSession.rows.enumerated() {
            for c in 0..<count where position == "r\(r + 1)c\(c + 1)" { return ("r\(r)c\(c)", r, c) }
        }
        return nil
    }
    func recognition(seconds: Double) throws -> Recognition {
        guard hexes.count == 19, Set(hexes.map(\.position)).count == 19 else {
            throw BoardError.invalid("Gemini must return 19 unique land hexes. The response was not applied.")
        }
        let robber = robberPosition.flatMap(Self.nativeID)?.0
        if robberPosition != nil && robber == nil { throw BoardError.invalid("Gemini returned an invalid Robber position.") }
        let predictions = try hexes.map { tile -> Prediction in
            guard let (id, row, col) = Self.nativeID(tile.position) else { throw BoardError.invalid("Gemini returned an invalid tile coordinate.") }
            guard tile.number == nil || TileDraft.numbers.contains(tile.number!) else { throw BoardError.invalid("Gemini returned an invalid number token.") }
            return Prediction(tileID: id, row: row, col: col, terrain: tile.terrain, number: tile.number,
                candidateNumber: nil, numberStatus: "requires_review", terrainScore: 0, numberScore: 0,
                possibleOcclusion: robber == id)
        }
        return Recognition(tiles: predictions, calibrationMode: "gemini_calibrated_layout", fitResidual: 0,
            warning: "The photo was calibrated locally before upload. Gemini reads the fixed 3-4-5-4-3 grid; no CV classification scores are produced. Confirm every value against the calibrated photo. Ports remain in the raw response and are not included in board_config_v1.", processingSeconds: seconds)
    }
}

struct GeminiService {
    static let prompt = """
    You are a Catan board setup recognition system. Analyze the supplied photograph of a standard
    3-4 player Catan board. Identify 19 land hexes, terrain, resource, visible number tokens and ports.
    The supplied image has ALREADY been perspective-corrected and oriented locally.
    Keep this exact orientation. Do not rotate, mirror, reorient or choose another top row.
    The land centers form five horizontal rows of 3, 4, 5, 4, 3 hexes.
    Their normalized image centers are x=0.5+(column-(count-1)/2)*0.14171325,
    y=0.5+(row-2)*0.12272727, using zero-based row/column only in this formula.
    Use the following ONE-based output IDs, top to bottom and left to right:
    r1c1,r1c2,r1c3; r2c1,r2c2,r2c3,r2c4; r3c1,r3c2,r3c3,r3c4,r3c5;
    r4c1,r4c2,r4c3,r4c4; r5c1,r5c2,r5c3.
    Terrain values: forest,hills,pasture,fields,mountains,desert, or null when uncertain.
    Resource values: lumber,brick,wool,grain,ore,none, or null when uncertain.
    Number values: 2,3,4,5,6,8,9,10,11,12 or null for Desert/unreadable.
    Ports: position, ratio (2 or 3 or null), resource (lumber,brick,wool,grain,ore or null for generic).
    robber_position is the visible Robber's hex position, or null when uncertain. It does not replace
    the underlying terrain or number. Never infer a covered number from board inventory.
    Return only JSON with hexes, ports, and robber_position. Do not invent invisible information.
    """
    static var schema: [String: Any] {
        let nullableString: [String: Any] = ["type": ["string", "null"]]
        return ["type": "object", "properties": [
            "hexes": ["type":"array", "minItems":19, "maxItems":19, "items":["type":"object", "properties":[
                "position":["type":"string"],
                "terrain":["type":["string","null"],"enum":Terrain.allCases.map { $0.rawValue as Any } + [NSNull()]],
                "resource":nullableString, "number":["type":["integer","null"],"enum":TileDraft.numbers.map { $0 as Any } + [NSNull()]]
            ],"required":["position","terrain","resource","number"]]],
            "ports":["type":"array","items":["type":"object","properties":["position":["type":"string"],"ratio":["type":["integer","null"]],"resource":nullableString],"required":["position","ratio","resource"]]],
            "robber_position":nullableString
        ], "required":["hexes","ports","robber_position"]]
    }
    static func request(image: Data, apiKey: String, model: String) throws -> URLRequest {
        let key = try GeminiAPI.key(apiKey)
        let model = try GeminiAPI.modelID(model)
        guard !image.isEmpty, image.count < 12 * 1024 * 1024 else { throw BoardError.invalid("Choose a smaller image for the Gemini inline request (under 12 MiB after preparation).") }
        let url = URL(string: "https://generativelanguage.googleapis.com/v1beta/models/\(model):generateContent")!
        var request = URLRequest(url: url); request.httpMethod = "POST"; request.timeoutInterval = 120
        request.setValue(key, forHTTPHeaderField: "x-goog-api-key")
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        let body: [String: Any] = ["contents":[["role":"user","parts":[["text":prompt],["inline_data":["mime_type":"image/jpeg","data":image.base64EncodedString()]]]]],
            "generationConfig":["responseMimeType":"application/json","responseJsonSchema":schema]]
        request.httpBody = try JSONSerialization.data(withJSONObject: body)
        return request
    }
    static func parse(_ data: Data, status: Int, seconds: Double) throws -> (Recognition, Data) {
        guard data.count <= 4 * 1024 * 1024 else { throw BoardError.invalid("Gemini returned an oversized response.") }
        guard status == 200 else { throw GeminiAPI.failure(data, status: status, operation: "Gemini recognition failed") }
        struct Envelope: Decodable {
            struct Candidate: Decodable {
                struct Content: Decodable {
                    struct Part: Decodable { let text: String?; let thought: Bool? }
                    let parts: [Part]
                }
                let finishReason: String?
                let content: Content?
            }
            let candidates: [Candidate]?
        }
        guard let envelope = try? JSONDecoder().decode(Envelope.self, from: data) else {
            throw BoardError.invalid("Gemini returned an unreadable response. Retry; your previous board was kept.")
        }
        guard let candidate = envelope.candidates?.first, candidate.finishReason == "STOP", let parts = candidate.content?.parts else {
            throw BoardError.invalid("Gemini returned a blocked, incomplete, or empty response. The board was not replaced.")
        }
        let text = parts.filter { $0.thought != true }.compactMap(\.text).joined()
        guard let raw = text.data(using: .utf8), raw.count < 1024 * 1024 else { throw BoardError.invalid("Gemini returned an invalid or oversized JSON result.") }
        guard let board = try? JSONDecoder().decode(GeminiBoard.self, from: raw) else {
            throw BoardError.invalid("Gemini returned JSON that does not match the board format. Try another model or photo; your previous board was kept.")
        }
        return (try board.recognition(seconds: seconds), raw)
    }
    func run(image: Data, apiKey: String, model: String, session suppliedSession: URLSession? = nil) async throws -> (Recognition, Data) {
        let request = try Self.request(image: image, apiKey: apiKey, model: model)
        let session = suppliedSession ?? GeminiAPI.session()
        defer { if suppliedSession == nil { session.invalidateAndCancel() } }
        let start = Date()
        let data: Data, response: URLResponse
        do { (data, response) = try await session.data(for: request) }
        catch { throw GeminiAPI.networkFailure(error) }
        try Task.checkCancellation()
        guard let response = response as? HTTPURLResponse else { throw BoardError.invalid("No HTTP response from Gemini.") }
        return try Self.parse(data, status: response.statusCode, seconds: Date().timeIntervalSince(start))
    }
}

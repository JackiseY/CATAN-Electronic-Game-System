import Foundation

struct GeminiModel: Decodable, Identifiable, Equatable, Sendable {
    let name: String
    let displayName: String?
    let supportedGenerationMethods: [String]?
    var id: String { name.hasPrefix("models/") ? String(name.dropFirst(7)) : name }
    var title: String { displayName ?? id }
}

struct GeminiModelPage: Decodable {
    let models: [GeminiModel]?
    let nextPageToken: String?
}

// The API uses fixed HTTPS endpoints. Reject redirects instead of forwarding a
// user-provided credential header to any redirected destination.
final class GeminiRedirectPolicy: NSObject, URLSessionTaskDelegate, @unchecked Sendable {
    func urlSession(_ session: URLSession, task: URLSessionTask,
                    willPerformHTTPRedirection response: HTTPURLResponse,
                    newRequest request: URLRequest,
                    completionHandler: @escaping (URLRequest?) -> Void) {
        completionHandler(nil)
    }
}

// Shared request validation and errors never echo the key or raw provider errors.
enum GeminiAPI {
    static func key(_ value: String) throws -> String {
        // Pasting from a browser can include invisible boundary formatting.
        // Trim only the boundary; never silently join or rewrite key contents.
        let boundary = CharacterSet.whitespacesAndNewlines.union(CharacterSet(charactersIn: "\u{200B}\u{200E}\u{200F}\u{FEFF}\u{2060}"))
        let key = value.trimmingCharacters(in: boundary)
        guard !key.isEmpty, key != "YOUR_GEMINI_API_KEY" else {
            throw BoardError.invalid("Enter your Gemini API key. The placeholder cannot make requests.")
        }
        if key.contains("…") || key.contains("...") {
            throw BoardError.invalid("The pasted text contains an ellipsis. Use Copy API key in Google AI Studio to copy the full value.")
        }
        let invisibleFormatting = CharacterSet(charactersIn: "\u{200B}\u{200E}\u{200F}\u{FEFF}\u{2060}")
        if key.unicodeScalars.contains(where: { invisibleFormatting.contains($0) }) {
            throw BoardError.invalid("The key contains hidden formatting inside it. Clear the field and copy the complete key again using Google AI Studio's copy button.")
        }
        if key.unicodeScalars.contains(where: { CharacterSet.whitespacesAndNewlines.contains($0) }) {
            throw BoardError.invalid("The key contains spaces or line breaks inside it. Clear the field and paste only the complete key.")
        }
        if key.contains("\"") || key.contains("'") || key.contains("`") || key.contains("“") || key.contains("”") {
            throw BoardError.invalid("The key contains quotation marks. Paste the key value without surrounding quotes or code formatting.")
        }
        // Google decides credential validity. Do not assume a fixed key prefix,
        // length or alphabet; allow printable ASCII while rejecting hidden/control
        // characters that cannot safely represent this HTTP header value.
        guard key.unicodeScalars.allSatisfy({ (0x21...0x7E).contains($0.value) }) else {
            throw BoardError.invalid("The key contains hidden formatting or non-English characters inside it. Clear the field and copy the key again using Google AI Studio's copy button.")
        }
        return key
    }
    static func modelID(_ value: String) throws -> String {
        let value = value.trimmingCharacters(in: .whitespacesAndNewlines)
        let id = value.hasPrefix("models/") ? String(value.dropFirst(7)) : value
        guard id.range(of: "^[A-Za-z0-9._-]+$", options: .regularExpression) != nil else {
            throw BoardError.invalid("Enter a valid Gemini model ID, such as gemini-3.5-flash-lite.")
        }
        return id
    }
    static func session() -> URLSession {
        let config = URLSessionConfiguration.ephemeral
        config.timeoutIntervalForRequest = 120; config.timeoutIntervalForResource = 180
        config.urlCache = nil; config.httpCookieStorage = nil
        return URLSession(configuration: config, delegate: GeminiRedirectPolicy(), delegateQueue: nil)
    }
    static func failure(_ data: Data, status: Int, operation: String) -> BoardError {
        struct Envelope: Decodable {
            struct Failure: Decodable {
                struct Detail: Decodable { let reason: String? }
                let message: String?
                let details: [Detail]?
            }
            let error: Failure?
        }
        let error = (try? JSONDecoder().decode(Envelope.self, from: data))?.error
        let reasons = error?.details?.compactMap(\.reason) ?? []
        let message = error?.message?.lowercased() ?? ""
        let reason: String
        if reasons.contains("API_KEY_INVALID") || reasons.contains("API_KEY_EXPIRED") || message.contains("api key not valid") || message.contains("api key expired") {
            reason = "The API key is invalid or expired. Replace it with a Gemini API key from Google AI Studio."
        } else {
            switch status {
            case 400: reason = "The selected model rejected the request. Choose an image-capable Gemini model with structured JSON output. Check project billing and region availability if the problem continues."
            case 401, 403: reason = "The key or project is not permitted to use this API. Check API key restrictions, Gemini API access, billing, and regional availability in Google AI Studio."
            case 404: reason = "This model is unavailable for this key or endpoint. Refresh the model list and choose another model."
            case 413: reason = "The photo is too large. Import a smaller image."
            case 429: reason = "Quota or rate limit reached. Check your project's quota/billing and retry later."
            case 500...599: reason = "Google's service is temporarily unavailable. Retry later."
            default: reason = "The request failed. Check the connection and retry."
            }
        }
        return BoardError.invalid("\(operation) (HTTP \(status)). \(reason)")
    }
    static func networkFailure(_ error: Error) -> Error {
        guard let urlError = error as? URLError else { return error }
        switch urlError.code {
        case .cancelled: return CancellationError()
        case .timedOut: return BoardError.invalid("Gemini timed out. Try again or select a faster model. Your previous board was kept.")
        case .notConnectedToInternet, .networkConnectionLost, .cannotFindHost, .cannotConnectToHost:
            return BoardError.invalid("Cannot connect to Gemini. Check your internet connection and try again.")
        default: return BoardError.invalid("The secure connection to Gemini failed. Check your network and try again.")
        }
    }
}

enum GeminiModelCatalog {
    // Official image-input + structured-output model pages checked 2026-11-20.
    // Presets are selectable offline; account access is established only by Google.
    static let presets: [GeminiModel] = [
        GeminiModel(name: "models/gemini-3.5-flash-lite", displayName: "Gemini 3.5 Flash-Lite", supportedGenerationMethods: ["generateContent"]),
        GeminiModel(name: "models/gemini-3.6-flash", displayName: "Gemini 3.6 Flash", supportedGenerationMethods: ["generateContent"]),
        GeminiModel(name: "models/gemini-3.8-flash", displayName: "Gemini 3.8 Flash", supportedGenerationMethods: ["generateContent"])
    ]
    static func request(apiKey: String, page: String? = nil) throws -> URLRequest {
        let raw = apiKey.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !raw.isEmpty, raw != "YOUR_GEMINI_API_KEY" else { throw BoardError.invalid("Enter your Gemini API key before loading models.") }
        let key = try GeminiAPI.key(raw)
        var url = URLComponents(string: "https://generativelanguage.googleapis.com/v1beta/models")!
        url.queryItems = [URLQueryItem(name: "pageSize", value: "100")]
        if let page { url.queryItems?.append(URLQueryItem(name: "pageToken", value: page)) }
        var request = URLRequest(url: url.url!); request.timeoutInterval = 30
        request.setValue(key, forHTTPHeaderField: "x-goog-api-key")
        return request
    }
    static func boardCandidate(_ model: GeminiModel) -> Bool {
        let id = model.id.lowercased()
        // The catalog has no reliable image/JSON modality flags. Exclude obvious
        // specialized models; remaining candidates still need generation access.
        let specialized = ["embedding", "tts", "audio", "live", "image", "banana", "transcrib", "robotics", "decision", "computer-use", "deep-research"]
        return model.name.hasPrefix("models/gemini-") &&
            model.supportedGenerationMethods?.contains("generateContent") == true &&
            !specialized.contains(where: { id.contains($0) })
    }
    static func parse(_ data: Data, status: Int) throws -> GeminiModelPage {
        guard data.count <= 4 * 1024 * 1024 else { throw BoardError.invalid("Google returned an oversized model list.") }
        guard status == 200 else { throw GeminiAPI.failure(data, status: status, operation: "Could not load Gemini models") }
        guard let page = try? JSONDecoder().decode(GeminiModelPage.self, from: data) else {
            throw BoardError.invalid("Google returned an unreadable model list. Retry or use a preset model.")
        }
        return GeminiModelPage(models: page.models?.filter(boardCandidate), nextPageToken: page.nextPageToken)
    }
    static func load(apiKey: String, session suppliedSession: URLSession? = nil) async throws -> [GeminiModel] {
        let session = suppliedSession ?? GeminiAPI.session()
        defer { if suppliedSession == nil { session.invalidateAndCancel() } }
        var token: String?, seen = Set<String>(), models: [GeminiModel] = []
        for _ in 0..<20 {
            try Task.checkCancellation()
            let request = try request(apiKey: apiKey, page: token)
            let data: Data, response: URLResponse
            do { (data, response) = try await session.data(for: request) }
            catch { throw GeminiAPI.networkFailure(error) }
            try Task.checkCancellation()
            guard let http = response as? HTTPURLResponse else { throw BoardError.invalid("No response from the Gemini model catalog.") }
            let page = try parse(data, status: http.statusCode)
            models += page.models ?? []
            guard let next = page.nextPageToken, !next.isEmpty else {
                var ids = Set<String>()
                return models.filter { ids.insert($0.id).inserted }.sorted { $0.id < $1.id }
            }
            guard seen.insert(next).inserted else { throw BoardError.invalid("The model list could not be completed. Retry or enter a model ID manually.") }
            token = next
        }
        throw BoardError.invalid("The model list is too long. Enter a model ID manually.")
    }
}

import Foundation

// URLSession exercises the actual request/response path, but every request is
// intercepted locally. No real key, photograph upload, or quota is used.
final class GeminiMockProtocol: URLProtocol, @unchecked Sendable {
    struct Reply { let status: Int; let data: Data; var error: URLError? = nil }
    private static let lock = NSLock()
    nonisolated(unsafe) private static var replies: [Reply] = []
    nonisolated(unsafe) private static var received: [URLRequest] = []
    static func reset(_ values: [Reply]) { lock.lock(); defer { lock.unlock() }; replies=values; received=[] }
    static var requests: [URLRequest] { lock.lock(); defer { lock.unlock() }; return received }
    override class func canInit(with request: URLRequest) -> Bool { true }
    override class func canonicalRequest(for request: URLRequest) -> URLRequest { request }
    override func startLoading() {
        Self.lock.lock()
        Self.received.append(request)
        let reply = Self.replies.isEmpty ? Reply(status:500,data:Data()) : Self.replies.removeFirst()
        Self.lock.unlock()
        if let error=reply.error { client?.urlProtocol(self,didFailWithError:error); return }
        let response=HTTPURLResponse(url:request.url!,statusCode:reply.status,httpVersion:"HTTP/1.1",headerFields:["Content-Type":"application/json"])!
        client?.urlProtocol(self,didReceive:response,cacheStoragePolicy:.notAllowed)
        client?.urlProtocol(self,didLoad:reply.data)
        client?.urlProtocolDidFinishLoading(self)
    }
    override func stopLoading() {}
}

@main struct GeminiNetworkTests {
    static func check(_ condition: @autoclosure () -> Bool, _ label: String) throws {
        if !condition() { throw BoardError.invalid("FAILED: " + label) }
        print("PASS: " + label)
    }
    static func json(_ object: Any) throws -> Data { try JSONSerialization.data(withJSONObject:object) }
    static func fixture() throws -> Data {
        var hexes: [[String:Any]]=[]
        for (r,count) in BoardSession.rows.enumerated() { for c in 0..<count {
            hexes.append(["position":"r\(r+1)c\(c+1)","terrain":"forest","resource":"lumber","number":5])
        } }
        // Deliberately violates inventory: it must reach editable review, never
        // become automatically confirmed or be silently repaired by the service.
        let board=try json(["hexes":hexes,"ports":[],"robber_position":NSNull()])
        return try json(["candidates":[["finishReason":"STOP","content":["parts":[["text":String(decoding:board,as:UTF8.self)]]]]]])
    }
    static func tryKey(_ value: String) -> String? { try? GeminiAPI.key(value) }
    static func main() async throws {
        let config=URLSessionConfiguration.ephemeral; config.protocolClasses=[GeminiMockProtocol.self]
        let session=URLSession(configuration:config); defer { session.invalidateAndCancel() }
        let redirectURL = URL(string: "https://example.invalid/redirect")!
        let redirectResponse = HTTPURLResponse(url: redirectURL, statusCode: 302, httpVersion: nil, headerFields: nil)!
        var rejectedRedirect = false
        GeminiRedirectPolicy().urlSession(session, task: session.dataTask(with: redirectURL),
            willPerformHTTPRedirection: redirectResponse, newRequest: URLRequest(url: redirectURL)) { request in
                rejectedRedirect = request == nil
            }
        try check(rejectedRedirect, "credential-bearing redirects are refused")
        try check(GeminiSettings.load().apiKey.isEmpty, "public settings never preload credentials")
        let oversized = Data(repeating: 32, count: 4 * 1024 * 1024 + 1)
        try check((try? GeminiModelCatalog.parse(oversized, status: 200)) == nil, "oversized model envelope rejected")
        try check((try? GeminiService.parse(oversized, status: 200, seconds: 0)) == nil, "oversized recognition envelope rejected")
        let key="local-test-key-only"
        let first=try json(["models":[
            ["name":"models/gemini-3.5-flash-lite","supportedGenerationMethods":["generateContent"]],
            ["name":"models/gemini-3.8-flash-tts","supportedGenerationMethods":["generateContent"]],
            ["name":"models/gemma-test","supportedGenerationMethods":["generateContent"]]
        ],"nextPageToken":"a+b/c"])
        let second=try json(["models":[
            ["name":"models/gemini-3.8-flash","supportedGenerationMethods":["generateContent"]],
            ["name":"models/gemini-3.5-flash-lite","supportedGenerationMethods":["generateContent"]],
            ["name":"models/gemini-embedding-test","supportedGenerationMethods":["embedContent"]]
        ]])
        GeminiMockProtocol.reset([.init(status:200,data:first),.init(status:200,data:second)])
        let models=try await GeminiModelCatalog.load(apiKey:"  \(key)\n",session:session)
        try check(models.map(\.id)==["gemini-3.5-flash-lite","gemini-3.8-flash"],"pagination, duplicate removal and specialized-model filtering")
        let requests=GeminiMockProtocol.requests
        try check(requests.count==2 && requests.allSatisfy { $0.value(forHTTPHeaderField:"x-goog-api-key")==key && $0.httpMethod=="GET" },"catalog checks the entered key without uploading a photo")
        let query=URLComponents(url:requests[1].url!,resolvingAgainstBaseURL:false)?.queryItems
        try check(query?.first(where:{$0.name=="pageToken"})?.value=="a+b/c","page token survives URL encoding")
        try check(requests.allSatisfy { !($0.url?.absoluteString.contains(key) ?? true) },"key never appears in URL")
        for preset in GeminiModelCatalog.presets {
            let request=try GeminiService.request(image:Data([0xff,0xd8,0xff]),apiKey:key,model:"models/"+preset.id)
            try check(request.url?.path=="/v1beta/models/\(preset.id):generateContent","selected endpoint: "+preset.id)
            let body=try JSONSerialization.jsonObject(with:request.httpBody!) as! [String:Any]
            let generation=body["generationConfig"] as! [String:Any]
            try check(generation["responseMimeType"] as? String=="application/json" && generation["responseJsonSchema"] != nil,"structured JSON for "+preset.id)
            let contents=body["contents"] as! [[String:Any]], parts=contents[0]["parts"] as! [[String:Any]]
            let image=parts[1]["inline_data"] as! [String:Any]
            try check(image["mime_type"] as? String=="image/jpeg" && image["data"] as? String==Data([0xff,0xd8,0xff]).base64EncodedString(),"inline JPEG encoding")
            GeminiMockProtocol.reset([.init(status:200,data:try fixture())])
            let (recognition,raw)=try await GeminiService().run(image:Data([0xff,0xd8,0xff]),apiKey:key,model:preset.id,session:session)
            let board=try BoardSession(prediction:recognition,json:raw)
            try check(recognition.tiles.count==19 && !board.isConfirmed && !board.issues.isEmpty,"network result becomes an unconfirmed editable board")
            try check(GeminiMockProtocol.requests.count==1 && GeminiMockProtocol.requests[0].httpMethod=="POST","one explicit generation request, no automatic retry")
        }
        for status in [400,403,404,429,503] {
            let error=try json(["error":["message":"Do not echo secret \(key)","details":[["reason":status==400 ? "API_KEY_INVALID" : "TEST"]]]])
            GeminiMockProtocol.reset([.init(status:status,data:error)])
            do {
                _=try await GeminiService().run(image:Data([1]),apiKey:key,model:"gemini-3.5-flash-lite",session:session)
                throw BoardError.invalid("FAILED: accepted HTTP error")
            } catch {
                try check(error.localizedDescription.contains("HTTP \(status)") && !error.localizedDescription.contains(key),"actionable/redacted HTTP \(status) error")
                if status==400 { try check(error.localizedDescription.contains("key is invalid"),"invalid key is not misreported as a model error") }
            }
        }
        GeminiMockProtocol.reset([.init(status:0,data:Data(),error:URLError(.timedOut))])
        do { _=try await GeminiService().run(image:Data([1]),apiKey:key,model:"gemini-3.5-flash-lite",session:session); throw BoardError.invalid("FAILED: timeout accepted") }
        catch { try check(error.localizedDescription.contains("timed out"),"network timeout explanation") }
        GeminiMockProtocol.reset([.init(status:200,data:first),.init(status:200,data:first)])
        do { _=try await GeminiModelCatalog.load(apiKey:key,session:session); throw BoardError.invalid("FAILED: pagination cycle accepted") }
        catch { try check(error.localizedDescription.contains("could not be completed"),"pagination cycle rejection") }
        GeminiMockProtocol.reset([])
        do { _=try await GeminiModelCatalog.load(apiKey:"YOUR_GEMINI_API_KEY",session:session); throw BoardError.invalid("FAILED: placeholder accepted") }
        catch { try check(GeminiMockProtocol.requests.isEmpty,"placeholder is rejected before networking") }
        do { _=try GeminiAPI.key("key\nInjected: header"); throw BoardError.invalid("FAILED: header injection accepted") }
        catch { try check(error.localizedDescription.contains("spaces or line breaks"),"embedded whitespace/header injection rejected") }
        let trimmed = try GeminiAPI.key("\u{FEFF}\u{200B} \(key)\n\u{2060}")
        try check(trimmed == key, "invisible boundary formatting is removed without altering the key")
        try check(tryKey("key.with+printable=symbols") == "key.with+printable=symbols", "provider validates printable credential formats")
        for (value, expected) in [("key\u{200B}middle", "hidden formatting"), ("…abcd", "ellipsis"), ("\"key\"", "quotation marks"), ("key\r\nheader", "spaces or line breaks")] {
            do { _ = try GeminiAPI.key(value); throw BoardError.invalid("FAILED: malformed key accepted") }
            catch { try check(error.localizedDescription.contains(expected), "specific redacted paste diagnostic: " + expected) }
        }
        print("All Gemini mocked-network checks passed. No live API request was made.")
    }
}

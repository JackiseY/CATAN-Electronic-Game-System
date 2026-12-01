import Foundation
import CoreGraphics

@main
struct ModelTests {
    static var checks = 0
    static func check(_ condition: @autoclosure () -> Bool, _ message: String) throws {
        guard condition() else { throw BoardError.invalid("TEST FAILED: " + message) }
        checks += 1
    }
    static func rejects(_ message: String, _ body: () throws -> Void) throws {
        do { try body() } catch { checks += 1; return }
        throw BoardError.invalid("TEST FAILED: expected rejection: " + message)
    }
    static func syntheticRecognition() -> Recognition {
        let terrain: [Terrain] = Array(repeating: .forest, count: 4) + Array(repeating: .pasture, count: 4) + Array(repeating: .fields, count: 4) + Array(repeating: .hills, count: 3) + Array(repeating: .mountains, count: 3) + [.desert]
        let numbers = [2,3,3,4,4,5,5,6,6,8,8,9,9,10,10,11,11,12]
        var tiles: [Prediction] = []
        for (r,count) in BoardSession.rows.enumerated() { for c in 0..<count {
            let i = tiles.count
            tiles.append(Prediction(tileID: "r\(r)c\(c)", row: r, col: c, terrain: terrain[i], number: i < 18 ? numbers[i] : nil, candidateNumber: nil, numberStatus: "recognized", terrainScore: 0.8, numberScore: 0.8, possibleOcclusion: false))
        } }
        return Recognition(tiles: tiles, calibrationMode: "synthetic_test_only", fitResidual: 0, warning: "", processingSeconds: 0)
    }
    static func modelTests() throws {
        let prediction = syntheticRecognition(), raw = Data("immutable prediction".utf8)
        var session = try BoardSession(prediction: prediction, json: raw)
        try check(session.draft.tiles.count == 19, "19 standard IDs")
        try check(session.draft.tiles.map(\.id) == BoardSession.ids, "row-major ordering")
        for (n,pips) in [2:1,3:2,4:3,5:4,6:5,8:5,9:4,10:3,11:2,12:1] { try check(TileDraft.pips(for:n)==pips,"pips for \(n)") }
        try check(TileDraft.pips(for: nil) == 0 && TileDraft.pips(for: 7) == 0, "unknown and 7 have no pips")
        try rejects("unreviewed board") { try session.confirm() }
        try rejects("unconfirmed export") { _ = try session.exportData() }
        session.change { state in state.orientationConfirmed=true; state.robberTileID="r4c2"; for i in state.tiles.indices { state.tiles[i].reviewed=true } }
        try check(session.issues.isEmpty,"valid standard board")
        try session.confirm(); try check(session.isConfirmed,"confirmation")
        let payload=try session.exportData()
        let decoded=try JSONDecoder().decode(BoardConfiguration.self,from:payload)
        try check(decoded.tiles.count==19 && decoded.robberTileID=="r4c2","wire payload")
        let object=try JSONSerialization.jsonObject(with:payload) as! [String:Any]
        let wireTiles=object["tiles"] as! [[String:Any]]
        try check(wireTiles.last!["number"] is NSNull,"Desert null must be explicit")
        try check(wireTiles[0]["pips"]==nil && wireTiles[0]["hsv"]==nil,"wire excludes diagnostics")
        var tile=session.draft.tiles[0]; let original=tile.number; tile.number=12
        session.edit(tile,robber:true)
        try check(!session.isConfirmed,"edit invalidates confirmation")
        try check(session.draft.robberTileID==tile.id,"moving Robber replaces old placement")
        try check(!session.issues.isEmpty,"incorrect inventory blocked")
        try rejects("edited export") { _=try session.exportData() }
        session.undo()
        try check(session.draft.tiles[0].number==original && session.draft.robberTileID=="r4c2","undo restores board and Robber")
        try check(!session.isConfirmed,"undo does not restore stale confirmation")
        try session.confirm()
        let roundTrip=try JSONDecoder().decode(BoardSession.self,from:JSONEncoder().encode(session))
        try check(roundTrip.isConfirmed && roundTrip.rawPredictionJSON==raw,"draft round-trip preserves audit and valid confirmation")
        session.change { $0.tiles[0].number=nil }
        try rejects("unknown number") { try session.confirm() }
        session.undo(); session.change { $0.tiles[18].number=2 }
        try rejects("Desert number") { try session.confirm() }
        session.undo(); session.change { $0.robberTileID="invalid" }
        try rejects("invalid Robber ID") { try session.confirm() }
        session.reset()
        try check(session.rawPredictionJSON==raw && session.prediction.tiles[0].number==original,"reset preserves raw prediction")
        try check(session.draft.robberTileID==nil && !session.draft.orientationConfirmed,"reset clears manual assertions")
        var duplicate=prediction.tiles; duplicate[18]=duplicate[0]
        try rejects("duplicate IDs") { _=try BoardSession(prediction:Recognition(tiles:duplicate,calibrationMode:"test",fitResidual:0,warning:"",processingSeconds:0),json:raw) }
    }
    static func geminiFixture() throws -> Data {
        let tiles=syntheticRecognition().tiles.map { p -> [String:Any] in
            ["position":"r\(p.row+1)c\(p.col+1)","terrain":p.terrain!.rawValue,"resource":"none","number":p.number as Any? ?? NSNull()]
        }
        return try JSONSerialization.data(withJSONObject:["hexes":tiles,"ports":[],"robber_position":"r5c3"])
    }
    static func envelope(_ data: Data, reason: String="STOP") throws -> Data {
        try JSONSerialization.data(withJSONObject:["candidates":[["finishReason":reason,"content":["parts":[["text":"ignored reasoning","thought":true],["text":String(data:data,encoding:.utf8)!]]]]]])
    }
    static func geminiTests() throws {
        let board=try geminiFixture()
        let (prediction,raw)=try GeminiService.parse(envelope(board),status:200,seconds:1.2)
        try check(prediction.tiles[0].id=="r0c0" && prediction.tiles[18].id=="r4c2","one-based API coordinates converted exactly once")
        try check(prediction.tiles[18].possibleOcclusion,"Robber remains a suggestion")
        var session=try BoardSession(prediction:prediction,json:raw)
        try check(session.draft.robberTileID=="r4c2" && !session.isConfirmed,"Gemini Robber appears in the draft without auto-confirmation")
        try check(raw==board,"raw Gemini payload preserved")
        try rejects("whole-board confirmation still requires orientation") { try session.confirm(reviewAll:true) }
        session.change { $0.orientationConfirmed=true }
        try check(session.issuesForConfirmation(reviewAll:true).isEmpty,"MLLM can confirm without opening individual hexes")
        try check(session.draft.tiles.allSatisfy { !$0.reviewed },"previewing confirmation does not mark tiles reviewed")
        try session.confirm(reviewAll:true)
        let exported=try JSONDecoder().decode(BoardConfiguration.self,from:session.exportData())
        try check(session.isConfirmed && exported.robberTileID=="r4c2","whole-board confirmation exports the predicted Robber")
        session.reset()
        try check(session.draft.robberTileID=="r4c2" && !session.isConfirmed,"reset restores the MLLM Robber suggestion")
        session.change { $0.orientationConfirmed=true; $0.tiles[0].number=12 }
        try rejects("whole-board confirmation does not bypass token inventory") { try session.confirm(reviewAll:true) }
        try check(session.draft.tiles.allSatisfy { !$0.reviewed },"failed confirmation does not mark tiles reviewed")
        session.reset(); session.change { $0.orientationConfirmed=true; $0.tiles[0].terrain = .hills }
        try rejects("whole-board confirmation does not bypass terrain inventory") { try session.confirm(reviewAll:true) }
        session.reset(); session.change { $0.orientationConfirmed=true; $0.robberTileID=nil }
        try rejects("whole-board confirmation does not invent a missing Robber") { try session.confirm(reviewAll:true) }

        try rejects("placeholder API key") { _=try GeminiService.request(image:Data([1]),apiKey:"YOUR_GEMINI_API_KEY",model:"test") }
        try rejects("URL injection") { _=try GeminiService.request(image:Data([1]),apiKey:"test-placeholder",model:"bad/key?value") }
        let request=try GeminiService.request(image:Data([1,2,3]),apiKey:"test-placeholder",model:"gemini-test")
        try check(request.url?.host=="generativelanguage.googleapis.com" && request.url?.query==nil,"fixed HTTPS endpoint without key in URL")
        try check(request.value(forHTTPHeaderField:"x-goog-api-key")=="test-placeholder","key sent in header")
        let body=try JSONSerialization.jsonObject(with:request.httpBody!) as! [String:Any]
        try check(body["generationConfig"] != nil,"structured output requested")
        try rejects("HTTP 429") { _=try GeminiService.parse(Data(),status:429,seconds:0) }
        try rejects("truncated candidate") { _=try GeminiService.parse(envelope(board,reason:"MAX_TOKENS"),status:200,seconds:0) }
        try rejects("blocked response") { _=try GeminiService.parse(Data("{\"promptFeedback\":{\"blockReason\":\"SAFETY\"}}".utf8),status:200,seconds:0) }
        var object=try JSONSerialization.jsonObject(with:board) as! [String:Any]
        var tiles=object["hexes"] as! [[String:Any]]; tiles[18]=tiles[0]; object["hexes"]=tiles
        try rejects("duplicate Gemini coordinates") { _=try GeminiService.parse(envelope(JSONSerialization.data(withJSONObject:object)),status:200,seconds:0) }
        object=try JSONSerialization.jsonObject(with:board) as! [String:Any]; tiles=object["hexes"] as! [[String:Any]]; tiles[0]["number"]=7; object["hexes"]=tiles
        try rejects("Gemini number 7") { _=try GeminiService.parse(envelope(JSONSerialization.data(withJSONObject:object)),status:200,seconds:0) }
        try rejects("malformed JSON") { _=try GeminiService.parse(envelope(Data("not JSON".utf8)),status:200,seconds:0) }
    }
    static func tryFilename(_ name: String) -> String? { try? ConfirmedBoardExport.filename(name) }
    static func exportAndCoordinatesTests() throws {
        var session = try BoardSession(prediction: syntheticRecognition(), json: Data())
        try rejects("unconfirmed preview") { _ = try ConfirmedBoardExport(session: session) }
        session.change { draft in
            draft.orientationConfirmed = true; draft.robberTileID = "r4c2"
            for i in draft.tiles.indices { draft.tiles[i].reviewed = true }
        }
        try session.confirm()
        let snapshot = try ConfirmedBoardExport(session: session)
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: folder) }
        let url = try snapshot.write(named: "Meeting board.JSON", directory: folder)
        try check(url.lastPathComponent == "Meeting board.json", "one JSON extension")
        let saved = try Data(contentsOf: url)
        try check(saved == snapshot.data && saved.count <= 8192, "preview and file contain identical bytes within payload limit")
        let wire = try JSONDecoder().decode(BoardConfiguration.self, from: saved)
        try check(wire.tiles.count == 19 && wire.tiles.last?.number == nil && wire.robberTileID == "r4c2", "named file preserves schema, Desert null and Robber")
        try check(tryFilename("Game night") == "Game night.json", "spaces preserved in shared filename")
        try check(tryFilename("\u{68CB}\u{76D8}") == "\u{68CB}\u{76D8}.json", "Unicode filename preserved")
        let second = try snapshot.write(named: "Meeting board", directory: folder)
        try check(second != url && FileManager.default.fileExists(atPath: url.path), "same name never overwrites a previously shared file")
        for name in ["", "  ", ".json", "../escape", "a/b", "a\\b", ".hidden", "a:b", String(repeating:"x",count:101)] {
            try rejects("invalid filename") { _ = try ConfirmedBoardExport.filename(name) }
        }
        session.change { $0.tiles[0].number = 8 }
        try rejects("edited preview") { _ = try ConfirmedBoardExport(session: session) }
        try check(snapshot.data == saved, "shared confirmed snapshot is immutable")
        var tile = TileDraft(id: "r0c0", terrain: .desert, number: nil)
        for number in TileDraft.numbers {
            tile.number = number
            try check(tile.correctionIssue != nil, "Desert conflict is explicit for every allowed number")
            tile.terrain = .forest
            try check(tile.correctionIssue == nil && tile.number == number, "terrain correction preserves selected number")
            tile.terrain = .desert
        }
        tile.number = nil
        try check(tile.correctionIssue == nil, "Desert without number is allowed")
        for dimensions in [(CGSize(width:1600,height:900), CGSize(width:360,height:650)),
                           (CGSize(width:900,height:1600), CGSize(width:650,height:360))] {
            let map = PhotoCoordinates(image:dimensions.0, canvas:dimensions.1)
            for point in [CGPoint.zero, CGPoint(x:0.2,y:0.8), CGPoint(x:1,y:1)] {
                let back = map.normalizedPoint(map.displayPoint(point))!
                try check(abs(back.x-point.x)<0.000001 && abs(back.y-point.y)<0.000001, "aspect-fit tap round trip")
            }
            try check(map.normalizedPoint(CGPoint(x:0,y:0)) == nil, "letterbox tap ignored")
        }
    }
    static func main() throws {
        try modelTests(); try geminiTests(); try exportAndCoordinatesTests()
        let catalog = Data("{\"models\":[{\"name\":\"models/gemini-test\",\"displayName\":\"Test model\",\"supportedGenerationMethods\":[\"generateContent\"]},{\"name\":\"models/embedding-test\",\"supportedGenerationMethods\":[\"embedContent\"]}],\"nextPageToken\":\"page2\"}".utf8)
        let page = try GeminiModelCatalog.parse(catalog, status: 200)
        try check(page.models?.count == 1 && page.models?.first?.id == "gemini-test", "catalog excludes non-generation models")
        try check(page.nextPageToken == "page2", "catalog retains pagination")
        try rejects("catalog placeholder") { _ = try GeminiModelCatalog.request(apiKey: "YOUR_GEMINI_API_KEY") }
        try rejects("catalog auth failure") { _ = try GeminiModelCatalog.parse(Data(), status: 403) }
        let catalogRequest = try GeminiModelCatalog.request(apiKey: "test-placeholder", page: "a+b/c")
        try check(catalogRequest.url?.host == "generativelanguage.googleapis.com" && catalogRequest.value(forHTTPHeaderField: "x-goog-api-key") == "test-placeholder", "catalog uses fixed host and key header")
        try check(catalogRequest.url?.query?.contains("test-placeholder") == false, "catalog URL excludes API key")
        print("Passed \(checks) model and Gemini contract checks. No live API request was made.")
    }
}

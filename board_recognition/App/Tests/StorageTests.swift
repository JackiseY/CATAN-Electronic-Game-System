import Foundation
@main struct StorageTests {
    static func main() async throws {
        let directory=URL(fileURLWithPath:FileManager.default.currentDirectoryPath).appendingPathComponent(".build/storage-tests")
        let raw=try Data(contentsOf:URL(fileURLWithPath:".build/native-sample/result.json"))
        let prediction=try JSONDecoder().decode(Recognition.self,from:raw)
        let session=try BoardSession(prediction:prediction,json:raw)
        let assets=CVAssets(source:Data([1,2,3]),warped:Data([4,5,6]))
        let storage=DraftStorage(filename:"cv.json",directory:directory)
        try await storage.save(SavedDraft(session:session,assets:assets),generation:1)
        var changed=session
        changed.change { $0.robberTileID="r0c0" }
        try await storage.save(SavedDraft(session:changed,assets:assets),generation:3)
        try await storage.save(SavedDraft(session:session,assets:assets),generation:2)
        guard let loaded=try await storage.load(),loaded.session.draft.robberTileID=="r0c0",loaded.assets.source==assets.source,loaded.session.rawPredictionJSON==raw else { throw BoardError.invalid("Draft persistence or stale-save protection failed") }
        try await storage.clear(generation: 4)
        try await storage.save(SavedDraft(session: session, assets: assets), generation: 3)
        guard try await storage.load() == nil else { throw BoardError.invalid("Old write resurrected a cleared draft") }
        try await storage.save(SavedDraft(session: changed, assets: assets), generation: 5)
        try await storage.clear(generation: 4)
        guard try await storage.load()?.session.draft.robberTileID == "r0c0" else { throw BoardError.invalid("Stale clear removed a newer draft") }
        let gemini=DraftStorage(filename:"gemini.json",directory:directory)
        try await gemini.save(SavedDraft(session:session,assets:assets),generation:1)
        guard try await gemini.load()?.session.draft.robberTileID==nil else { throw BoardError.invalid("Independent drafts were mixed") }
        try Data("corrupt".utf8).write(to:directory.appendingPathComponent("cv.json"))
        var rejected=false
        do { _=try await storage.load() } catch { rejected=true }
        guard rejected else { throw BoardError.invalid("Corrupt draft was accepted") }
        print("Passed draft save/restore, assets, raw audit, stale-save prevention, engine isolation, and corrupt-file checks.")
    }
}

import Foundation
import SwiftUI
import ImageIO
import UniformTypeIdentifiers

struct CloudCalibration: Sendable {
    let images: CVAssets
    let mode: String
    let residual: Double
    let warning: String
}

actor CVService {
    // Rectify the full board and compress a clean upload; do not classify terrain locally.
    func calibrateCloud(source: Data, corners: [[Double]], rotation: Int) throws -> CloudCalibration {
        try Task.checkCancellation()
        guard let resources = Bundle.main.resourceURL?.appendingPathComponent("AppResources") else {
            throw BoardError.invalid("App resources are missing.")
        }
        let output = try CVBridge.calibrate(image: source,
            corners: corners.map { $0.map { NSNumber(value: $0) } }, rotation: rotation, resources: resources)
        guard let warped = output["warped"], let overlay = output["overlay"], let json = output["json"] else {
            throw BoardError.invalid("Calibration did not produce a complete board preview.")
        }
        struct Details: Decodable { let mode: String; let residual: Double; let warning: String }
        let details = try JSONDecoder().decode(Details.self, from: json)
        let jpeg = try ImagePreparation.cloudJPEG(warped)
        try Task.checkCancellation()
        return CloudCalibration(images: CVAssets(source: source, warped: jpeg, overlay: overlay),
                                mode: details.mode, residual: details.residual, warning: details.warning)
    }

    // Normalize EXIF orientation and image size before native CV sees pixel coordinates.
    func prepare(_ data: Data) throws -> Data { try ImagePreparation.normalized(data) }
    // Bridge the on-device recognizer into Swift and require complete review assets.
    func run(source: Data, reference: Bool, corners: [[Double]]) throws -> (Data, CVAssets) {
        try Task.checkCancellation()
        guard let resources = Bundle.main.resourceURL?.appendingPathComponent("AppResources") else {
            throw BoardError.invalid("App resources are missing.")
        }
        let referenceData = reference ? try ImagePreparation.normalized(Data(contentsOf: resources.appendingPathComponent("reference_board.jpeg"))) : nil
        let output = try CVBridge.recognize(image: source, reference: referenceData,
            corners: corners.map { $0.map { NSNumber(value: $0) } }, resources: resources)
        try Task.checkCancellation()
        guard let json = output["json"], let warped = output["warped"], let overlay = output["overlay"], let sampling = output["sampling"] else {
            throw BoardError.invalid("The CV engine returned an incomplete result.")
        }
        return (json, CVAssets(source: source, warped: warped, overlay: overlay, sampling: sampling))
    }
}

@MainActor final class BoardStore: ObservableObject {
    @Published var session: BoardSession?
    @Published var assets = CVAssets()
    @Published var busy = false
    @Published var activity = ""
    @Published var error: String?
    @Published var useReference = false
    @Published var corners: [CGPoint] = [] {
        didSet { if isGemini && corners != oldValue { invalidateCloudCalibration() } }
    }
    @Published var cloudCalibration: CloudCalibration?
    @Published var cloudOrientationConfirmed = false
    @Published private(set) var cloudRotation = 0
    @Published private(set) var requestStarted: Date?
    private let isGemini: Bool
    @Published var restored = false
    private let service = CVService()
    private let storage: DraftStorage
    private var task: Task<Void, Never>?
    private var jobID = UUID()
    private var generation = 0

    init(gemini: Bool = false, storageDirectory: URL? = nil) {
        isGemini = gemini
        storage = DraftStorage(filename: gemini ? "gemini-draft.json" : "draft.json", directory: storageDirectory)
        let id = jobID
        busy = true; activity = "Restoring draft…"
        task = Task {
            do {
                #if DEBUG
                if storageDirectory != nil,
                   ProcessInfo.processInfo.arguments.contains("--ui-testing"),
                   let fixture = ProcessInfo.processInfo.environment["CATAN_UI_REVIEW_FIXTURE"],
                   let data = fixture.data(using: .utf8) {
                    session = try BoardSession(prediction: JSONDecoder().decode(Recognition.self, from: data), json: data)
                    if gemini, let resources = Bundle.main.resourceURL?.appendingPathComponent("AppResources") {
                        let photo = try await service.prepare(Data(contentsOf: resources.appendingPathComponent("sample_board.jpeg")))
                        let calibration = try await service.calibrateCloud(source: photo, corners: [], rotation: 0)
                        assets = calibration.images
                    }
                    activity = "Synthetic UI review fixture. Not a recognition result."
                    busy = false
                    return
                }
                #endif
                let saved = try await storage.load()
                guard jobID == id else { return }
                if let saved {
                    session = saved.session; assets = saved.assets; restored = true
                    activity = "Saved draft restored."
                } else {
                    activity = "Choose Photos, Files, or Sample to begin."
                }
            } catch { if jobID == id { self.error = "Could not restore draft: \(error.localizedDescription)" } }
            if jobID == id { busy = false }
        }
    }
    func cancel() {
        task?.cancel(); jobID = UUID(); busy = false; requestStarted = nil
        activity = "Cancelled. An in-progress native operation may finish in the background; its result is discarded."
    }
    func importPhoto(_ data: Data, sample: Bool = false) {
        cancel(); let id = jobID
        busy = true; activity = "Preparing image…"; error = nil
        task = Task {
            do {
                let prepared = try await service.prepare(data)
                guard id == jobID, !Task.isCancelled else { return }
                clearPersistedDraft()
                cloudCalibration = nil; cloudOrientationConfirmed = false; cloudRotation = 0
                assets = CVAssets(source: prepared); session = nil; corners = []; useReference = sample; restored = false
                activity = isGemini ? "Image ready. Calibrate the board before sending." : "Image ready. Run CV or select six corners."
            } catch { if id == jobID { self.error = error.localizedDescription } }
            if id == jobID { busy = false }
        }
    }
    func loadSample() {
        do {
            guard let url = Bundle.main.resourceURL?.appendingPathComponent("AppResources/sample_board.jpeg") else { return }
            importPhoto(try Data(contentsOf: url), sample: true)
        } catch { self.error = error.localizedDescription }
    }
    func run() {
        guard !assets.source.isEmpty, !busy else { return }
        guard corners.isEmpty || corners.count == 6 else { error = "Choose all six corners or clear the selection."; return }
        let source = assets.source, reference = useReference, manual = corners.map { [Double($0.x), Double($0.y)] }
        // A failed recalibration must not leave an older board available to confirm.
        session = nil; assets = CVAssets(source: source)
        clearPersistedDraft()
        jobID = UUID(); let id = jobID
        busy = true; activity = "Calibrating and recognizing on this iPhone…"; error = nil
        task = Task {
            do {
                let (json, images) = try await service.run(source: source, reference: reference, corners: manual)
                guard id == jobID, !Task.isCancelled else { return }
                let prediction = try JSONDecoder().decode(Recognition.self, from: json)
                session = try BoardSession(prediction: prediction, json: json)
                assets = images; activity = "Recognition complete. Review the overlay and each hex."; restored = false
                persist()
            } catch {
                if id == jobID, !Task.isCancelled {
                    self.error = error.localizedDescription
                    activity = "Recognition failed. Review the photo or select six visible corners, then try again."
                }
            }
            if id == jobID { busy = false }
        }
    }
    private func invalidateCloudCalibration() {
        cancel()
        cloudCalibration = nil; cloudOrientationConfirmed = false; cloudRotation = 0
        session = nil; assets = CVAssets(source: assets.source)
        clearPersistedDraft()
        activity = "Corners changed. Calibrate the board again before sending."
    }
    func calibrateGemini(rotate: Bool = false) {
        guard !busy, !assets.source.isEmpty else { return }
        guard corners.isEmpty || corners.count == 6 else { error = "Choose all six corners or clear the selection."; return }
        let source = assets.source, manual = corners.map { [Double($0.x), Double($0.y)] }
        let rotation = rotate ? (cloudRotation + 1) % 6 : 0
        cloudCalibration = nil; cloudOrientationConfirmed = false; session = nil
        clearPersistedDraft()
        assets = CVAssets(source: source)
        jobID = UUID(); let id = jobID
        busy = true; activity = "Calibrating and compressing the board on this iPhone…"; error = nil
        task = Task {
            do {
                let result = try await service.calibrateCloud(source: source, corners: manual, rotation: rotation)
                guard id == jobID, !Task.isCancelled else { return }
                cloudCalibration = result; assets = result.images; cloudRotation = rotation
                activity = "Calibration ready. Check the grid and confirm the top row before sending."
            } catch {
                if id == jobID, !Task.isCancelled { self.error = error.localizedDescription; activity = "Calibration failed. Check the photo or select six outer sea-frame corners." }
            }
            if id == jobID { busy = false }
        }
    }
    func runGemini(apiKey: String, model: String) {
        guard !busy, !assets.source.isEmpty else { return }
        guard let calibration = cloudCalibration, cloudOrientationConfirmed else {
            error = "Calibrate the board and confirm its top row before sending to Gemini."; return
        }
        jobID = UUID(); let id = jobID
        requestStarted = Date()
        busy = true; activity = "Uploading calibrated board and waiting for Gemini…"; error = nil
        task = Task {
            do {
                let (result, json) = try await GeminiService().run(image: calibration.images.warped, apiKey: apiKey, model: model)
                let prediction = Recognition(tiles: result.tiles, calibrationMode: "gemini_" + calibration.mode,
                    fitResidual: calibration.residual, warning: result.warning, processingSeconds: result.processingSeconds)
                guard jobID == id, !Task.isCancelled else { return }
                session = try BoardSession(prediction: prediction, json: json)
                assets = calibration.images
                activity = "Gemini result received. Check orientation, terrain, numbers, and Robber placement."
                restored = false; persist()
            } catch { if jobID == id, !Task.isCancelled { self.error = error.localizedDescription; activity = "Gemini request failed. The previous board was kept; review the error before retrying." } }
            if jobID == id { busy = false; requestStarted = nil }
        }
    }
    func update(_ change: (inout BoardSession) -> Void) {
        guard !busy, var next = session else { return }
        change(&next); session = next; persist()
    }
    func confirm(reviewAll: Bool = false) {
        guard !busy, var next = session else { return }
        do { try next.confirm(reviewAll: reviewAll); session = next; persist() } catch { self.error = error.localizedDescription }
    }
    private func clearPersistedDraft() {
        generation += 1
        let version = generation
        Task {
            do { try await storage.clear(generation: version) }
            catch {
                if version == generation { self.error = "Could not clear the previous draft: \(error.localizedDescription)" }
            }
        }
    }
    private func persist() {
        guard let session else { return }
        generation += 1
        let value = SavedDraft(session: session, assets: assets), version = generation
        Task {
            do { try await storage.save(value, generation: version) }
            catch { if version == generation { self.error = "Draft was not saved: \(error.localizedDescription)" } }
        }
    }
}

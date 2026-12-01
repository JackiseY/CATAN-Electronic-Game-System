import XCTest
import UIKit
@testable import BoardRecognition

final class CVBridgeRegressionTests: XCTestCase {
    func testMalformedNativeResourcesReturnErrorsWithoutCrashing() throws {
        let root = try XCTUnwrap(Bundle.main.resourceURL?.appendingPathComponent("AppResources"))
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: folder) }
        try FileManager.default.copyItem(at: root, to: folder)
        let profiles = folder.appendingPathComponent("terrain_profiles.json")
        let original = try Data(contentsOf: profiles)
        for invalid in ["[]", "{}", "{\"profiles\":[]}"] {
            try Data(invalid.utf8).write(to: profiles)
            XCTAssertThrowsError(try CVBridge.recognize(image: fixture(), reference: nil, corners: [], resources: folder))
        }
        try original.write(to: profiles)
        let manifest = folder.appendingPathComponent("Templates/manifest.json")
        for invalid in ["{}", "[]", "[{\"file\":\"../private.png\",\"number\":2}]"] {
            try Data(invalid.utf8).write(to: manifest)
            XCTAssertThrowsError(try CVBridge.recognize(image: fixture(), reference: nil, corners: [], resources: folder))
        }
        XCTAssertThrowsError(try CVBridge.calibrate(image: Data(), corners: [], rotation: 0, resources: root))
    }
    func testPublicBundleDoesNotContainDeveloperCredentials() throws {
        let resources = try XCTUnwrap(Bundle.main.resourceURL?.appendingPathComponent("AppResources"))
        XCTAssertFalse(FileManager.default.fileExists(atPath: resources.appendingPathComponent("GeminiConfig.local.json").path))
        XCTAssertEqual(GeminiSettings.load().apiKey, "")
    }
    @MainActor
    func testNewImportClearsPersistedPreviousBoard() async throws {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: folder) }
        let store = BoardStore(storageDirectory: folder)
        try await waitUntilIdle(store)
        store.loadSample(); try await waitUntilIdle(store)
        store.run(); try await waitUntilIdle(store)
        XCTAssertNotNil(store.session)
        store.importPhoto(try fixture()); try await waitUntilIdle(store)
        let restored = BoardStore(storageDirectory: folder)
        try await waitUntilIdle(restored)
        XCTAssertNil(restored.session)
    }
    func testCloudCalibrationCompressionAndRotation() async throws {
        let service = CVService()
        let source = try await service.prepare(fixture())
        let result = try await service.calibrateCloud(source: source, corners: [], rotation: 0)
        XCTAssertEqual(result.images.source, source, "Cloud preparation must keep the CV source unchanged.")
        XCTAssertEqual(result.mode, "automatic_frame")
        let image = try XCTUnwrap(UIImage(data: result.images.warped))
        XCTAssertEqual(image.size, CGSize(width: 2200, height: 2200))
        XCTAssertLessThanOrEqual(result.images.warped.count, 1500 * 1024)
        XCTAssertLessThan(result.images.warped.count, source.count)
        XCTAssertFalse(result.images.overlay.isEmpty)
        // Re-running the existing recognizer on the compressed board checks that
        // its tile centers and number glyphs remain useful after calibration.
        let resources = try XCTUnwrap(Bundle.main.resourceURL?.appendingPathComponent("AppResources"))
        let corners = [240.0,300,0,60,120,180].map { degree -> [NSNumber] in
            let a = degree * .pi / 180
            return [NSNumber(value: (550+500*cos(a))/1100), NSNumber(value: (550+500*sin(a))/1100)]
        }
        let output = try CVBridge.recognize(image: result.images.warped, reference: nil, corners: corners, resources: resources)
        let recognition = try JSONDecoder().decode(Recognition.self, from: XCTUnwrap(output["json"]))
        XCTAssertEqual(recognition.tiles.compactMap(\.number).count, 18)
        XCTAssertEqual(recognition.tiles.map(\.number), [4,3,6,9,10,8,11,11,8,2,nil,6,4,5,3,9,10,5,12])
        let rotated = try await service.calibrateCloud(source: source, corners: [], rotation: 1)
        XCTAssertNotEqual(rotated.images.warped, result.images.warped)
        let fullTurn = try await service.calibrateCloud(source: source, corners: [], rotation: 6)
        XCTAssertEqual(fullTurn.images.warped, result.images.warped)
        for (name, data) in [("Calibrated upload", result.images.warped), ("Calibration grid", result.images.overlay), ("Rotated upload", rotated.images.warped)] {
            let attachment = XCTAttachment(image: try XCTUnwrap(UIImage(data: data)))
            attachment.name = name; attachment.lifetime = .keepAlways; add(attachment)
        }
        print("Cloud image: source=\(source.count) bytes, upload=\(result.images.warped.count) bytes, dimensions=\(image.size)")
    }
    func testCloudCalibrationRejectsIncompleteBoards() async throws {
        for name in ["blank", "blue_hex", "harbor_crop", "land_crop"] {
            do {
                _ = try await CVService().calibrateCloud(source: fixture(name), corners: [], rotation: 0)
                XCTFail("Invalid board must not be sent to the cloud: " + name)
            } catch { XCTAssertTrue(error.localizedDescription.contains("Please provide")) }
        }
    }
    @MainActor
    func testCloudSendRequiresCalibrationAndOrientationAndInvalidatesOnChanges() async throws {
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: directory) }
        let store = BoardStore(gemini: true, storageDirectory: directory)
        try await waitUntilIdle(store)
        store.importPhoto(try fixture()); try await waitUntilIdle(store)
        store.runGemini(apiKey: "local-test-only", model: "test")
        XCTAssertTrue(store.error?.contains("Calibrate") == true)
        XCTAssertFalse(store.busy)
        store.calibrateGemini(); try await waitUntilIdle(store)
        XCTAssertNotNil(store.cloudCalibration)
        store.runGemini(apiKey: "local-test-only", model: "test")
        XCTAssertTrue(store.error?.contains("confirm its top row") == true)
        XCTAssertFalse(store.busy)
        store.cloudOrientationConfirmed = true
        store.calibrateGemini(rotate: true); try await waitUntilIdle(store)
        XCTAssertFalse(store.cloudOrientationConfirmed)
        store.cloudOrientationConfirmed = true
        store.corners = [CGPoint(x: 0.5, y: 0.5)]
        XCTAssertNil(store.cloudCalibration)
        XCTAssertFalse(store.cloudOrientationConfirmed)
        XCTAssertTrue(store.assets.warped.isEmpty)
        XCTAssertNil(store.session)
        store.calibrateGemini()
        XCTAssertTrue(store.error?.contains("six corners") == true)
    }
    private func sampleData() throws -> Data {
        let resources = try XCTUnwrap(Bundle.main.resourceURL?.appendingPathComponent("AppResources"))
        return try Data(contentsOf: resources.appendingPathComponent("sample_board.jpeg"))
    }
    private func fixture(_ name: String = "number5") throws -> Data {
        let url = try XCTUnwrap(Bundle(for: Self.self).url(forResource: name, withExtension: "jpg", subdirectory: "Fixtures"))
        return try Data(contentsOf: url)
    }
    func testRepeatedNativeErrorsSurvivePoolDrainAndSwiftCatch() async throws {
        let service = CVService()
        for _ in 0..<32 {
            do {
                _ = try await service.run(source: Data([1, 2, 3, 4]), reference: false, corners: [])
                XCTFail("Invalid image data must be rejected.")
            } catch {
                await Task.yield()
                let failure = error as NSError
                XCTAssertEqual(failure.domain, "BoardCV")
                XCTAssertTrue(failure.localizedDescription.contains("image"))
            }
        }
    }
    func testNumber5UsesFrameArtworkWithoutLandReference() async throws {
        let service = CVService()
        let source = try await service.prepare(fixture())
        let (json, _) = try await service.run(source: source, reference: false, corners: [])
        let recognition = try JSONDecoder().decode(Recognition.self, from: json)
        XCTAssertEqual(recognition.tiles.count, 19)
        XCTAssertEqual(recognition.calibrationMode, "automatic_frame")
        // Development labels were visually checked on number5, not used as
        // appearance exemplars. This exercises ImageIO preparation + the iOS bridge.
        let terrain: [Terrain] = [.hills,.mountains,.pasture,.mountains,.fields,.fields,.forest,
            .pasture,.forest,.hills,.desert,.pasture,.fields,.mountains,.fields,.forest,
            .forest,.pasture,.hills]
        let numbers: [Int?] = [4,3,6,9,10,8,11,11,8,2,nil,6,4,5,3,9,10,5,12]
        XCTAssertEqual(recognition.tiles.map(\.terrain), terrain.map { Optional($0) })
        XCTAssertEqual(recognition.tiles.map(\.number), numbers)
        XCTAssertEqual(recognition.tiles.filter { $0.number != nil }.count, 18)
        let diagnostics = try XCTUnwrap(JSONSerialization.jsonObject(with: json) as? [String: Any])
        XCTAssertEqual(diagnostics["harbor_regions_complete"] as? Bool, true)
    }
    func testOuterTrimCanContinueWhenInformationIsComplete() async throws {
        let service = CVService()
        let (json, _) = try await service.run(source: fixture("trim"), reference: false, corners: [])
        let diagnostics = try XCTUnwrap(JSONSerialization.jsonObject(with: json) as? [String: Any])
        XCTAssertEqual(diagnostics["frame_clipped"] as? Bool, true)
        XCTAssertEqual(diagnostics["harbor_regions_complete"] as? Bool, true)
        XCTAssertEqual((diagnostics["tiles"] as? [Any])?.count, 19)
    }
    func testMissingHarborAndLandRequestCompleteImage() async throws {
        for name in ["harbor_crop", "land_crop"] {
            do {
                _ = try await CVService().run(source: fixture(name), reference: false, corners: [])
                XCTFail("Missing board information must not be accepted.")
            } catch {
                XCTAssertTrue(error.localizedDescription.contains("Please provide a complete image."), error.localizedDescription)
            }
        }
    }
    func testWrongPhotosAndBlueHexWithoutTilesRequestCorrectBoard() async throws {
        for name in ["blank", "blue_hex"] {
            do {
                _ = try await CVService().run(source: fixture(name), reference: false, corners: [])
                XCTFail("A non-board image must be rejected.")
            } catch {
                XCTAssertTrue(error.localizedDescription.contains("Please provide the correct board."), error.localizedDescription)
            }
        }
    }
    func testCalibrationFailureDoesNotPreventNextRecognition() async throws {
        let service = CVService()
        do {
            _ = try await service.run(source: fixture("harbor_crop"), reference: false, corners: [])
            XCTFail("Missing harbor information must be rejected.")
        } catch { XCTAssertTrue(error.localizedDescription.contains("complete image")) }
        let sample = try await service.prepare(sampleData())
        let (json, images) = try await service.run(source: sample, reference: true, corners: [])
        let recognition = try JSONDecoder().decode(Recognition.self, from: json)
        XCTAssertEqual(recognition.tiles.count, 19)
        XCTAssertEqual(recognition.calibrationMode, "automatic_reference")
        XCTAssertFalse(images.warped.isEmpty)
        XCTAssertFalse(images.overlay.isEmpty)
    }
    @MainActor
    func testBoardStoreRetainsPhotoAndShowsCalibrationError() async throws {
        let directory = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at: directory) }
        let store = BoardStore(storageDirectory: directory)
        try await waitUntilIdle(store)
        store.importPhoto(try fixture("harbor_crop"))
        try await waitUntilIdle(store)
        XCTAssertNil(store.error)
        XCTAssertFalse(store.assets.source.isEmpty)
        XCTAssertFalse(store.useReference)
        let imported = store.assets.source
        store.run()
        try await waitUntilIdle(store)
        XCTAssertTrue(store.error?.contains("complete image") == true, store.error ?? "Missing calibration error")
        XCTAssertTrue(store.activity.hasPrefix("Recognition failed."))
        XCTAssertNil(store.session)
        XCTAssertEqual(store.assets.source, imported)
        XCTAssertFalse(store.busy)
    }
    @MainActor
    func testFailedRecalibrationDoesNotLeaveOldBoardConfirmable() async throws {
        let directory=FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        defer { try? FileManager.default.removeItem(at:directory) }
        let store=BoardStore(storageDirectory:directory)
        try await waitUntilIdle(store)
        store.loadSample();try await waitUntilIdle(store)
        store.run();try await waitUntilIdle(store)
        XCTAssertNotNil(store.session)
        let source=store.assets.source
        store.corners=Array(repeating:CGPoint(x:0.5,y:0.5),count:6)
        store.run();try await waitUntilIdle(store)
        XCTAssertNotNil(store.error)
        XCTAssertNil(store.session)
        XCTAssertTrue(store.assets.warped.isEmpty)
        XCTAssertEqual(store.assets.source,source)
        let restored = BoardStore(storageDirectory: directory)
        try await waitUntilIdle(restored)
        XCTAssertNil(restored.session, "Failed calibration must also clear the persisted board.")
    }
    private func matrix(_ json: Data) throws -> [[Double]] {
        let record = try XCTUnwrap(JSONSerialization.jsonObject(with: json) as? [String: Any])
        return try XCTUnwrap(record["homography"] as? [[Double]])
    }
    private func project(_ h: [[Double]], _ x: Double, _ y: Double) -> [Double] {
        let w = h[2][0]*x+h[2][1]*y+h[2][2]
        return [(h[0][0]*x+h[0][1]*y+h[0][2])/w, (h[1][0]*x+h[1][1]*y+h[1][2])/w]
    }
    private func inverse(_ m: [[Double]]) -> [[Double]] {
        let a=m[0][0], b=m[0][1], c=m[0][2], d=m[1][0], e=m[1][1], f=m[1][2], g=m[2][0], h=m[2][1], i=m[2][2]
        let determinant=a*(e*i-f*h)-b*(d*i-f*g)+c*(d*h-e*g)
        return [[e*i-f*h,c*h-b*i,b*f-c*e],[f*g-d*i,a*i-c*g,c*d-a*f],[d*h-e*g,b*g-a*h,a*e-b*d]].map { $0.map { $0/determinant } }
    }
    func testManualCornerNoiseIsRefinedAndOrientationPreserved() async throws {
        let service=CVService(), source=try await service.prepare(fixture())
        let (automatic, _)=try await service.run(source:source,reference:false,corners:[])
        let h=try matrix(automatic), inv=inverse(h)
        let image=try XCTUnwrap(UIImage(data:source))
        let angles=[240.0,300,0,60,120,180]
        let corners=angles.map { degree -> [Double] in
            let a=degree * .pi/180
            let p=project(inv,550+500*cos(a)+18,550+500*sin(a)-12)
            return [p[0]/image.size.width,p[1]/image.size.height]
        }
        for shift in [0,1] {
            let ordered=(0..<6).map { corners[($0+shift)%6] }
            let (json, _)=try await service.run(source:source,reference:false,corners:ordered)
            let recognized=try JSONDecoder().decode(Recognition.self,from:json)
            XCTAssertEqual(recognized.calibrationMode,"manual_refined")
            let manualH=try matrix(json)
            for (r,count) in BoardSession.rows.enumerated() { for c in 0..<count {
                let x=550+(Double(c)-Double(count-1)/2)*sqrt(3)*90, y=550+Double(r-2)*135
                let p=project(inv,x,y), actual=project(manualH,p[0],p[1])
                let a = -Double(shift) * .pi/3
                let expected=[550+(x-550)*cos(a)-(y-550)*sin(a),550+(x-550)*sin(a)+(y-550)*cos(a)]
                XCTAssertLessThan(hypot(actual[0]-expected[0],actual[1]-expected[1]),2,"Manual refinement must preserve the chosen top row.")
            } }
        }
    }
    func testEdgeMidpointsCannotMasqueradeAsManualCorners() async throws {
        let service=CVService(), source=try await service.prepare(fixture())
        let (json,_)=try await service.run(source:source,reference:false,corners:[])
        let inv=inverse(try matrix(json)), image=try XCTUnwrap(UIImage(data:source))
        let corners=[270.0,330,30,90,150,210].map { degree -> [Double] in
            let a=degree * .pi/180, p=project(inv,550+430*cos(a),550+430*sin(a))
            return [p[0]/image.size.width,p[1]/image.size.height]
        }
        do {
            _=try await service.run(source:source,reference:false,corners:corners)
            XCTFail("A low-residual fit to edge midpoints must not produce a misaligned board.")
        } catch { XCTAssertTrue(error.localizedDescription.contains("outer sea frame"),error.localizedDescription) }
    }
    @MainActor
    private func waitUntilIdle(_ store: BoardStore) async throws {
        let deadline = Date().addingTimeInterval(30)
        while store.busy && Date() < deadline { try await Task.sleep(nanoseconds: 20_000_000) }
        XCTAssertFalse(store.busy, "Background work timed out.")
    }
}

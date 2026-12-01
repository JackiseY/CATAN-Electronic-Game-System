import XCTest

final class CatanUITests: XCTestCase {
    private func launch(_ extra: [String] = []) -> XCUIApplication {
        continueAfterFailure = false
        let app = XCUIApplication()
        app.launchArguments = ["--ui-testing"] + extra
        if extra.contains("--review-fixture") {
            let validGemini = extra.contains("--gemini-valid-fixture")
            let terrains = Array(repeating:"forest",count:4)+Array(repeating:"pasture",count:4)+Array(repeating:"fields",count:4)+Array(repeating:"hills",count:3)+Array(repeating:"mountains",count:3)+["desert"]
            let numbers = [2,3,3,4,4,5,5,6,6,8,8,9,9,10,10,11,11,12]
            var tiles: [[String:Any]] = []
            for (r,count) in [3,4,5,4,3].enumerated() { for c in 0..<count {
                let i = tiles.count
                tiles.append(["tile_id":"r\(r)c\(c)","row":r,"col":c,"terrain":i == 0 && !validGemini ? "desert" : terrains[i],
                    "number":(i == 0 && !validGemini) || i == 18 ? NSNull() : numbers[i] as Any,"number_status":"test_only", "terrain_score":0.0,"number_score":0.0,"possible_occlusion":validGemini && i == 18])
            } }
            let json: [String:Any] = ["tiles":tiles,"calibration_mode":validGemini ? "gemini_calibrated_layout" : "synthetic_ui_fixture","fit_residual":0.0,"warning":"Test only","processing_seconds":0.0]
            app.launchEnvironment["CATAN_UI_REVIEW_FIXTURE"] = String(data:try! JSONSerialization.data(withJSONObject:json),encoding:.utf8)
        }
        app.launch()
        XCTAssertTrue(app.tabBars.buttons["MLLM"].waitForExistence(timeout: 15))
        return app
    }
    private func show(_ element: XCUIElement, in app: XCUIApplication) {
        for _ in 0..<9 {
            if element.exists && element.isHittable { return }
            app.swipeUp()
        }
        XCTAssertTrue(element.exists && element.isHittable, "Control is not reachable: \(element)")
    }
    private func snapshot(_ name: String, _ app: XCUIApplication) {
        let capture = XCTAttachment(screenshot: app.screenshot()); capture.name = name; capture.lifetime = .keepAlways; add(capture)
    }
    func testGeminiWholeBoardConfirmationWithRobber() {
        let app = launch(["--review-fixture", "--gemini-valid-fixture"])
        app.tabBars.buttons["MLLM"].tap(); app.buttons["providerGemini"].tap()
        show(app.buttons["r4c2"], in: app)
        XCTAssertTrue(app.buttons["r4c2"].label.contains("Robber"))
        XCTAssertFalse(app.buttons["r4c2"].label.contains("no Robber"))
        let orientation = app.switches["I verified the top row and physical orientation"]
        show(orientation, in: app); orientation.tap()
        show(app.buttons["confirmBoard"], in: app)
        // No hex editor or separate mark-all-reviewed button is opened.
        app.buttons["confirmBoard"].tap()
        XCTAssertTrue(app.navigationBars["Confirmed board JSON"].waitForExistence(timeout: 5))
        let json = app.staticTexts["jsonContents"].label
        XCTAssertTrue(json.contains("robber_tile_id"))
        XCTAssertTrue(json.contains("r4c2"))
        snapshot("MLLM whole-board confirmation includes Robber", app)
    }
    func testGeminiCalibrationBeforeUpload() {
        let app = launch()
        app.tabBars.buttons["MLLM"].tap(); app.buttons["providerGemini"].tap()
        show(app.buttons["loadSample"], in: app); app.buttons["loadSample"].tap()
        show(app.buttons["calibrateGemini"], in: app)
        XCTAssertFalse(app.buttons["sendGeminiPhoto"].isEnabled)
        app.buttons["calibrateGemini"].tap()
        XCTAssertTrue(app.buttons["calibratedPreview"].waitForExistence(timeout: 30))
        show(app.switches["cloudOrientation"], in: app)
        XCTAssertFalse(app.buttons["sendGeminiPhoto"].isEnabled)
        app.switches["cloudOrientation"].tap()
        XCTAssertTrue(app.buttons["sendGeminiPhoto"].isEnabled)
        snapshot("Calibrated cloud upload", app)
        show(app.buttons["rotateGemini"], in: app); app.buttons["rotateGemini"].tap()
        XCTAssertTrue(app.switches["cloudOrientation"].waitForExistence(timeout: 30))
        XCTAssertEqual(app.switches["cloudOrientation"].value as? String, "0")
        XCTAssertFalse(app.buttons["sendGeminiPhoto"].isEnabled)
        show(app.buttons["calibratedPreview"], in: app); app.buttons["calibratedPreview"].tap()
        XCTAssertTrue(app.navigationBars["Photo detail"].waitForExistence(timeout: 5))
        snapshot("Cloud calibration zoom", app)
        app.buttons["Done"].tap()
    }
    func testGeminiWholeBoardReviewZoom() {
        let app = launch(["--review-fixture"])
        app.tabBars.buttons["MLLM"].tap(); app.buttons["providerGemini"].tap()
        show(app.buttons["r0c0"], in: app); app.buttons["r0c0"].tap()
        let photo = app.buttons["tilePhotoDetail"]
        XCTAssertTrue(photo.waitForExistence(timeout: 15)); photo.tap()
        XCTAssertTrue(app.navigationBars["Whole board · r0c0"].waitForExistence(timeout: 5))
        let scroll = app.scrollViews.firstMatch
        scroll.pinch(withScale: 2.0, velocity: 1.0)
        scroll.swipeLeft()
        snapshot("Whole calibrated board zoomed for review", app)
        app.buttons["Done"].tap()
        XCTAssertTrue(app.buttons["saveTile"].exists)
    }
    func testProvidersAndGeminiPlaceholderKey() {
        let app = launch()
        XCTAssertFalse(app.staticTexts["Saved draft restored"].exists)
        snapshot("Catan home",app)
        XCTAssertFalse(app.tabBars.buttons["Gemini"].exists)
        app.tabBars.buttons["MLLM"].tap()
        snapshot("MLLM providers",app)
        show(app.buttons["providerChatGPT"],in:app);app.buttons["providerChatGPT"].tap()
        XCTAssertTrue(app.staticTexts["ChatGPT is coming later"].exists)
        snapshot("ChatGPT placeholder",app)
        app.navigationBars.buttons.element(boundBy:0).tap()
        show(app.buttons["providerClaude"],in:app);app.buttons["providerClaude"].tap()
        XCTAssertTrue(app.staticTexts["Claude is coming later"].exists)
        app.navigationBars.buttons.element(boundBy:0).tap()
        for _ in 0..<3 { app.swipeDown() }
        show(app.buttons["providerGemini"],in:app);app.buttons["providerGemini"].tap()
        show(app.buttons["loadGeminiModels"],in:app);app.buttons["loadGeminiModels"].tap()
        XCTAssertTrue(app.staticTexts["Enter your Gemini API key before loading models."].waitForExistence(timeout:5))
        snapshot("Gemini model setup",app)
    }
    func testGeminiPresetModelSelection() {
        let app = launch()
        app.tabBars.buttons["MLLM"].tap()
        app.buttons["providerGemini"].tap()
        let picker = app.buttons["geminiModelPicker"]
        show(picker, in: app); picker.tap()
        XCTAssertTrue(app.buttons["Gemini 3.5 Flash-Lite"].exists)
        XCTAssertTrue(app.buttons["Gemini 3.6 Flash"].exists)
        XCTAssertTrue(app.buttons["Gemini 3.8 Flash"].exists)
        snapshot("Gemini preset choices", app)
        app.buttons["Gemini 3.6 Flash"].tap()
        XCTAssertTrue(app.staticTexts["Selected: gemini-3.6-flash"].exists)
        show(picker, in: app); picker.tap()
        app.buttons["Gemini 3.8 Flash"].tap()
        XCTAssertTrue(app.staticTexts["Selected: gemini-3.8-flash"].exists)
        snapshot("Gemini selected model", app)
        let custom = app.switches["geminiCustomModel"]
        show(custom, in: app); custom.tap()
        XCTAssertTrue(app.textFields["geminiModel"].waitForExistence(timeout: 3))
        custom.tap()
        XCTAssertTrue(app.buttons["geminiModelPicker"].exists)
        // A blank key must fail locally without contacting Google.
        for _ in 0..<3 { app.swipeDown() }
        show(app.buttons["loadGeminiModels"], in: app)
        app.buttons["loadGeminiModels"].tap()
        XCTAssertTrue(app.staticTexts["Enter your Gemini API key before loading models."].waitForExistence(timeout: 3))
    }
    func testManualHelpAndSampleReview() {
        let app = launch()
        app.buttons["loadSample"].tap()
        show(app.buttons["cornerHelp"],in:app);app.buttons["cornerHelp"].tap()
        XCTAssertTrue(app.navigationBars["Manual corners guide"].waitForExistence(timeout:5))
        snapshot("Manual corners guide",app)
        app.buttons["closeCornerHelp"].tap()
        show(app.buttons["runCV"],in:app);app.buttons["runCV"].tap()
        XCTAssertTrue(app.staticTexts["Recognition complete. Review the overlay and each hex."].waitForExistence(timeout:30))
        show(app.buttons["r0c0"],in:app)
        snapshot("Recognized hex board",app)
        app.buttons["r0c0"].tap()
        XCTAssertTrue(app.buttons["saveTile"].waitForExistence(timeout:5))
        snapshot("Tile review",app)
        app.buttons["saveTile"].tap()
        show(app.buttons["Undo"],in:app)
        XCTAssertTrue(app.buttons["Undo"].isEnabled)
        app.buttons["Undo"].tap()
    }
    func testNumberCorrectionAndConfirmedFileShare() {
        let app = launch(["--review-fixture"])
        show(app.buttons["r0c0"],in:app); app.buttons["r0c0"].tap()
        show(app.buttons["numberChoice8"],in:app); app.buttons["numberChoice8"].tap()
        XCTAssertFalse(app.buttons["saveTile"].isEnabled,"Desert conflict must be explained, not hide the number choices.")
        show(app.buttons["terrainPicker"],in:app); app.buttons["terrainPicker"].tap()
        app.buttons["Forest"].tap()
        XCTAssertTrue(app.buttons["saveTile"].isEnabled)
        for number in [2,3,4,5,6,8,9,10,11,12] {
            let choice=app.buttons["numberChoice\(number)"]
            show(choice,in:app);choice.tap()
            XCTAssertTrue(choice.isSelected)
        }
        app.buttons["clearNumber"].tap()
        XCTAssertTrue(app.buttons["clearNumber"].label.contains("No number"))
        app.buttons["numberChoice2"].tap()
        snapshot("Number correction buttons",app)
        app.buttons["saveTile"].tap()
        XCTAssertTrue(app.buttons["r0c0"].label.contains("number 2"))
        app.buttons["r0c0"].tap()
        show(app.buttons["numberChoice2"],in:app)
        XCTAssertTrue(app.buttons["numberChoice2"].isSelected,"Saved number must survive reopening the editor.")
        app.buttons["saveTile"].tap()
        show(app.buttons["r4c2"],in:app);app.buttons["r4c2"].tap()
        let robber=app.switches["Robber is on this tile"]
        show(robber,in:app)
        robber.coordinate(withNormalizedOffset:CGVector(dx:0.93,dy:0.5)).tap()
        XCTAssertEqual(robber.value as? String,"1",app.debugDescription)
        app.buttons["saveTile"].tap()
        let orientation=app.switches["I verified the top row and physical orientation"]
        show(orientation,in:app);orientation.tap()
        show(app.buttons["I checked every tile against the photo"],in:app)
        app.buttons["I checked every tile against the photo"].tap()
        show(app.buttons["confirmBoard"],in:app)
        XCTAssertTrue(app.buttons["confirmBoard"].isEnabled,app.debugDescription)
        for problem in ["token", "terrain"] {
            for _ in 0..<3 { app.swipeDown() }
            show(app.buttons["r0c0"],in:app);app.buttons["r0c0"].tap()
            if problem == "token" {
                show(app.buttons["numberChoice12"],in:app);app.buttons["numberChoice12"].tap()
            } else {
                show(app.buttons["terrainPicker"],in:app);app.buttons["terrainPicker"].tap();app.buttons["Hills"].tap()
            }
            app.buttons["saveTile"].tap()
            show(app.buttons["confirmBoard"],in:app)
            XCTAssertTrue(app.buttons["confirmBoard"].isEnabled,"Invalid boards must still allow a confirmation attempt.")
            app.buttons["confirmBoard"].tap()
            let alert=app.alerts["Please correct the board"]
            XCTAssertTrue(alert.waitForExistence(timeout:5))
            let message=alert.staticTexts.allElementsBoundByIndex.map(\.label).joined(separator:" ")
            XCTAssertTrue(message.contains(problem == "token" ? "Token error" : "Terrain error"),message)
            XCTAssertTrue(message.contains(problem == "token" ? "Extra: 12 ×1" : "Extra: Hills ×1"),message)
            XCTAssertTrue(message.contains(problem == "token" ? "Missing: 2 ×1" : "Missing: Forest ×1"),message)
            snapshot(problem + " correction warning",app)
            alert.buttons["Choose again"].tap()
            XCTAssertFalse(app.buttons["viewJSON"].isEnabled)
            for _ in 0..<3 { app.swipeDown() }
            show(app.buttons["r0c0"],in:app);app.buttons["r0c0"].tap()
            if problem == "token" {
                show(app.buttons["numberChoice2"],in:app);app.buttons["numberChoice2"].tap()
            } else {
                show(app.buttons["terrainPicker"],in:app);app.buttons["terrainPicker"].tap();app.buttons["Forest"].tap()
            }
            app.buttons["saveTile"].tap()
            show(app.buttons["confirmBoard"],in:app)
        }
        app.buttons["confirmBoard"].tap()
        XCTAssertTrue(app.navigationBars["Confirmed board JSON"].waitForExistence(timeout:5))
        XCTAssertTrue(app.staticTexts["jsonContents"].label.contains("board_config_v1"))
        snapshot("Confirmed JSON preview",app)
        app.buttons["nameAndExport"].tap()
        XCTAssertTrue(app.textFields["exportFilename"].waitForExistence(timeout:5))
        app.buttons["exportBack"].tap()
        XCTAssertTrue(app.buttons["nameAndExport"].exists)
        app.buttons["nameAndExport"].tap()
        let name=app.textFields["exportFilename"]
        name.tap();name.press(forDuration:1.2)
        if app.menuItems["Select All"].exists { app.menuItems["Select All"].tap();name.typeText("Meeting board") }
        else { name.typeText(String(repeating:XCUIKeyboardKey.delete.rawValue,count:30)+"Meeting board") }
        app.buttons["shareJSON"].tap()
        XCTAssertTrue(app.otherElements["ActivityListView"].waitForExistence(timeout:5),app.debugDescription)
        XCTAssertEqual(app.otherElements["LP.CaptionBar.TopCaption"].label,"Meeting board")
        XCTAssertTrue(app.otherElements["LP.CaptionBar.BottomCaption"].label.contains("JSON"))
        snapshot("JSON system share sheet",app)
        app.buttons["header.closeButton"].tap()
        XCTAssertTrue(app.buttons["shareJSON"].waitForExistence(timeout:5))
        app.buttons["shareJSON"].tap()
        XCTAssertTrue(app.otherElements["ActivityListView"].waitForExistence(timeout:5))
        app.buttons["header.closeButton"].tap()
    }
    func testManualTapMappingAndRecognition() {
        let app=launch()
        app.buttons["loadSample"].tap()
        show(app.buttons["manualCorners"],in:app);app.buttons["manualCorners"].tap()
        let canvas=app.descendants(matching:.any).matching(identifier:"cornerCanvas").firstMatch
        XCTAssertTrue(canvas.waitForExistence(timeout:5),app.debugDescription)
        let size=canvas.frame.size
        let factor=min(size.width/1816,size.height/2420)
        let width=1816*factor,height=2420*factor
        // Known outer corners in the bundled source photo, in its reference orientation.
        let points:[[Double]]=[[0.979605,0.298392],[0.977064,0.695709],[0.521558,0.912049],[0.017469,0.709556],[0.021610,0.266890],[0.528086,0.074512]]
        for p in points {
            canvas.coordinate(withNormalizedOffset:CGVector(dx:0,dy:0))
                .withOffset(CGVector(dx:(size.width-width)/2+p[0]*width,dy:(size.height-height)/2+p[1]*height)).tap()
        }
        XCTAssertTrue(app.staticTexts["6/6 corners selected"].exists)
        snapshot("Manual corner touch positions",app)
        app.buttons["finishCorners"].tap()
        show(app.buttons["runCV"],in:app);app.buttons["runCV"].tap()
        XCTAssertTrue(app.staticTexts["Recognition complete. Review the overlay and each hex."].waitForExistence(timeout:30),app.debugDescription)
        show(app.buttons["r0c0"],in:app)
        XCTAssertTrue(app.buttons["r0c0"].label.contains("Mountains"),app.buttons["r0c0"].label)
        snapshot("Manual calibrated board",app)
        app.buttons["r0c0"].tap()
        snapshot("Manual aligned tile crop",app)
    }
    func testInstalledIconAndDisplayName() {
        let app=launch()
        XCUIDevice.shared.press(.home)
        let springboard=XCUIApplication(bundleIdentifier: "com.apple.springboard")
        let icon=springboard.icons.matching(identifier: "Catan").firstMatch
        for _ in 0..<4 {
            if icon.exists && icon.isHittable { break }
            springboard.swipeLeft()
        }
        XCTAssertTrue(icon.waitForExistence(timeout:5))
        snapshot("Installed Catan icon",springboard)
        icon.tap()
        XCTAssertTrue(app.tabBars.buttons["MLLM"].waitForExistence(timeout:10))
    }
    func testDarkAppearance() {
        let app=launch()
        snapshot("Catan dark home",app)
        app.tabBars.buttons["MLLM"].tap()
        snapshot("MLLM dark providers",app)
    }
    func testLargeTextProviderNavigation() {
        let app=launch(["-UIPreferredContentSizeCategoryName","UICTContentSizeCategoryAccessibilityXXXL"])
        app.tabBars.buttons["MLLM"].tap()
        show(app.buttons["providerClaude"],in:app);app.buttons["providerClaude"].tap()
        XCTAssertTrue(app.staticTexts["Claude is coming later"].exists)
        snapshot("Large text placeholder",app)
    }
}

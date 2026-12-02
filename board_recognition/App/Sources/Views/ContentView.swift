import SwiftUI
import PhotosUI
import UniformTypeIdentifiers

private struct PhotoPreview: Identifiable {
    let id = UUID()
    let data: Data
}

struct ContentView: View {
    let gemini: Bool
    @StateObject private var store: BoardStore
    @State private var apiKey: String
    @State private var model: String
    @State private var availableModels: [GeminiModel] = []
    @State private var loadingModels = false
    @State private var modelError: String?
    @State private var modelStatus: String?
    @State private var customModel = false
    @State private var modelTask: Task<Void, Never>?
    @State private var modelRequestID = UUID()
    init(gemini: Bool = false) {
        self.gemini = gemini
        #if DEBUG
        let testing = ProcessInfo.processInfo.arguments.contains("--ui-testing")
        let testDirectory = testing ? FileManager.default.temporaryDirectory.appendingPathComponent("CatanUITests-" + UUID().uuidString) : nil
        #else
        let testDirectory: URL? = nil
        #endif
        _store = StateObject(wrappedValue: BoardStore(gemini: gemini, storageDirectory: testDirectory))
        let settings = GeminiSettings.load()
        _apiKey = State(initialValue: settings.apiKey == "YOUR_GEMINI_API_KEY" ? "" : settings.apiKey)
        let initialModel = (try? GeminiAPI.modelID(settings.model)) ?? settings.model
        _model = State(initialValue: initialModel)
        _customModel = State(initialValue: !GeminiModelCatalog.presets.contains { $0.id == initialModel })
    }
    @State private var selection: PhotosPickerItem?
    @State private var importFiles = false
    @State private var manualCorners = false
    @State private var showCornerHelp = false
    @State private var selectedTile: TileDraft?
    @State private var preview = "Grid"
    @State private var zoomImage: PhotoPreview?
    @State private var showReset = false
    @State private var confirmedExport: ConfirmedBoardExport?
    @State private var confirmationIssues: String?
    @State private var photoTask: Task<Void, Never>?
    @State private var loadingPhoto = false
    @State private var importID = UUID()
    private var locked: Bool { store.busy || loadingPhoto }

    var body: some View {
        Group {
            ScrollView {
                VStack(alignment: .leading, spacing: 22) {
                    header
                    if gemini { geminiSettingsPanel }
                    importPanel
                    if !store.assets.source.isEmpty { if gemini { geminiPanel } else { calibrationPanel } }
                    if let session = store.session { editorPanel(session) }
                    if let message = store.error {
                        Label(message, systemImage: "exclamationmark.triangle.fill").font(.subheadline).foregroundStyle(.red)
                            .padding().frame(maxWidth: .infinity, alignment: .leading).background(CatanTheme.gold.opacity(0.15)).clipShape(RoundedRectangle(cornerRadius: 12))
                    }
                    if !store.activity.isEmpty { Text(store.activity).font(.caption).foregroundStyle(.secondary) }
                }.padding(20).padding(.bottom, 70)
            }.background(CatanTheme.canvas)
                .navigationTitle(gemini ? "Gemini" : "Catan").navigationBarTitleDisplayMode(.inline)
                .alert("Recognition could not finish", isPresented: Binding(get: { store.error != nil }, set: { if !$0 { store.error = nil } })) {
                    Button("OK", role: .cancel) { store.error = nil }
                } message: { Text(store.error ?? "Please check your board photo.") }
                .onChange(of: selection) { _, item in
                    photoTask?.cancel(); importID = UUID(); let id = importID
                    guard let item else { loadingPhoto = false; return }
                    loadingPhoto = true
                    photoTask = Task {
                        do {
                            guard let data = try await item.loadTransferable(type: Data.self) else { throw BoardError.invalid("The photo could not be loaded.") }
                            guard !Task.isCancelled, id == importID else { return }
                            store.importPhoto(data)
                        } catch { if id == importID, !Task.isCancelled { store.error = error.localizedDescription } }
                        if id == importID { loadingPhoto = false }
                    }
                }
                .fileImporter(isPresented: $importFiles, allowedContentTypes: [.image]) { result in
                    do {
                        let url = try result.get(); let access = url.startAccessingSecurityScopedResource()
                        defer { if access { url.stopAccessingSecurityScopedResource() } }
                        let size = try url.resourceValues(forKeys: [.fileSizeKey]).fileSize ?? 0
                        guard size <= 64 * 1024 * 1024 else { throw BoardError.invalid("Choose an image smaller than 64 MiB.") }
                        store.importPhoto(try Data(contentsOf: url))
                    } catch { store.error = error.localizedDescription }
                }
                .sheet(isPresented: $showCornerHelp) { CornerHelpView() }
                .sheet(isPresented: $manualCorners) { CornerEditor(source: store.assets.source, points: $store.corners) }
                .sheet(item: $selectedTile) { tile in
                    if let session = store.session, let prediction = session.prediction.tiles.first(where: { $0.id == tile.id }) {
                        TileEditor(tile: tile, robber: session.draft.robberTileID == tile.id, prediction: prediction, warped: store.assets.warped, source: store.assets.source, gemini: gemini) { tile, robber in
                            store.update { $0.edit(tile, robber: robber) }
                        }
                    }
                }
                .sheet(item: $zoomImage) { photo in
                    NavigationStack {
                        if let image = UIImage(data: photo.data) { ZoomableImage(image: image).navigationTitle("Photo detail").navigationBarTitleDisplayMode(.inline).toolbar { Button("Done") { zoomImage = nil } } }
                    }
                }
                .confirmationDialog("Reset all edits to the original CV predictions?", isPresented: $showReset, titleVisibility: .visible) {
                    Button("Reset predictions", role: .destructive) { store.update { $0.reset() } }
                }
                .sheet(item: $confirmedExport) { BoardExportView(export: $0) }

        }.tint(CatanTheme.accent)
            .alert("Please correct the board", isPresented: Binding(get: { confirmationIssues != nil }, set: { if !$0 { confirmationIssues = nil } })) {
                Button("Choose again", role: .cancel) { confirmationIssues = nil }
            } message: { Text(confirmationIssues ?? "") }
    }
    private func showExport(_ session: BoardSession) {
        do { confirmedExport = try ConfirmedBoardExport(session: session) }
        catch { store.error = error.localizedDescription }
    }
    private var header: some View {
        VStack(alignment: .leading, spacing: 12) {
            CatanHero(title: gemini ? "Recognize with Gemini" : "Set up your board",
                      subtitle: gemini ? "Choose a model, send a photo, then review your board." : "Import a photo, recognize each hex, then review and confirm.")
            HStack {
                Label(gemini ? "Cloud recognition" : "On-device CV", systemImage: gemini ? "network" : "iphone")
                Spacer()
                Text("19 HEXES").fontWeight(.semibold)
            }.font(.caption).foregroundStyle(.secondary)
            if store.restored { Label("Saved draft restored", systemImage: "arrow.clockwise").font(.caption) }
        }
    }
    private var importPanel: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("1  Import a board photo").font(.headline)
            HStack {
                PhotosPicker(selection: $selection, matching: .images) { Label("Photos", systemImage: "photo") }
                Button { importFiles = true } label: { Label("Files", systemImage: "folder") }
                Spacer()
                Button("Sample") { store.loadSample() }.accessibilityIdentifier("loadSample")
            }.buttonStyle(.bordered).disabled(locked)
            if locked {
                HStack {
                    ProgressView()
                    VStack(alignment: .leading, spacing: 4) {
                        Text(loadingPhoto ? "Loading photo…" : store.activity).font(.caption)
                        if let started = store.requestStarted {
                            TimelineView(.periodic(from: started, by: 1)) { context in
                                Text("Elapsed: \(Int(max(0, context.date.timeIntervalSince(started)))) s").font(.caption.monospacedDigit())
                            }
                        }
                    }
                    Spacer()
                    Button("Cancel") { photoTask?.cancel(); importID = UUID(); loadingPhoto = false; store.cancel() }
                }
            }
        }.catanCard()
    }
    private var modelChoices: [GeminiModel] {
        availableModels.isEmpty ? GeminiModelCatalog.presets : availableModels
    }
    private func refreshGeminiModels() {
        modelTask?.cancel(); modelRequestID = UUID(); let id = modelRequestID
        let key = apiKey
        loadingModels = true; modelError = nil; modelStatus = nil
        modelTask = Task {
            do {
                let choices = try await GeminiModelCatalog.load(apiKey: key)
                guard !Task.isCancelled, id == modelRequestID else { return }
                availableModels = choices
                if choices.isEmpty {
                    modelError = "The key reached Google, but no board-recognition candidates were listed. Presets remain available; check project access before sending."
                } else {
                    if !customModel && !choices.contains(where: { $0.id == model }) { model = choices[0].id }
                    modelStatus = "Key accepted for model listing. Loaded \(choices.count) model candidates. Image recognition access and quota are checked when you send."
                }
            } catch { if !Task.isCancelled, id == modelRequestID { modelError = error.localizedDescription } }
            if id == modelRequestID { loadingModels = false }
        }
    }
    private var geminiSettingsPanel: some View {
        VStack(alignment: .leading, spacing: 12) {
            Label("Gemini setup", systemImage: "slider.horizontal.3").font(.headline)
            SecureField("Gemini API key", text: $apiKey)
                .textInputAutocapitalization(.never).autocorrectionDisabled().textFieldStyle(.roundedBorder)
                .accessibilityIdentifier("geminiKey")
                .onChange(of: apiKey) { _, _ in
                    modelTask?.cancel(); modelRequestID = UUID(); loadingModels = false
                    availableModels = []; modelError = nil; modelStatus = nil
                }
            Text("Dots hide your key; they do not indicate an error. Tap Check key & refresh models to verify it with Google.")
                .font(.caption).foregroundStyle(.secondary)
            HStack {
                Link("Get an API key", destination: URL(string: "https://aistudio.google.com/apikey")!)
                Spacer()
                Button("Clear key") { apiKey = "" }.disabled(apiKey.isEmpty)
            }.font(.subheadline)
            Button(loadingModels ? "Loading models…" : "Check key & refresh models") { refreshGeminiModels() }
                .buttonStyle(.bordered).disabled(loadingModels).accessibilityIdentifier("loadGeminiModels")
            Text(availableModels.isEmpty ? "Model presets" : "Models returned by Google").font(.headline)
            if !customModel {
                Picker("Model", selection: $model) {
                    if !modelChoices.contains(where: { $0.id == model }) { Text(model).tag(model) }
                    ForEach(modelChoices) { Text($0.title).tag($0.id) }
                }.pickerStyle(.menu).accessibilityIdentifier("geminiModelPicker")
            }
            Toggle("Custom model ID", isOn: $customModel).accessibilityIdentifier("geminiCustomModel")
                .onChange(of: customModel) { _, custom in
                    if !custom && !modelChoices.contains(where: { $0.id == model }) { model = modelChoices[0].id }
                }
            if customModel {
                TextField("Model ID", text: $model).textInputAutocapitalization(.never).autocorrectionDisabled()
                    .textFieldStyle(.roundedBorder).accessibilityIdentifier("geminiModel")
            }
            Text("Selected: \(model)").font(.caption.monospaced()).textSelection(.enabled)
            Text(availableModels.isEmpty
                 ? "Presets support image input and JSON output. Refresh with your key to see current model candidates."
                 : "Specialized audio, image-generation and embedding models are hidden. Listing a model does not guarantee image/JSON support or project quota.")
                .font(.caption).foregroundStyle(.secondary)
            Text("Use a Google AI Studio API key. The same key can select different models allowed by its project. Your key stays in this session and is not saved in board drafts. Checking the key sends no photo.")
                .font(.caption).foregroundStyle(.secondary)
            if let modelStatus { Label(modelStatus, systemImage: "checkmark.circle").font(.caption).foregroundStyle(.secondary).accessibilityIdentifier("geminiModelStatus") }
            if let modelError { Text(modelError).font(.caption).foregroundStyle(.red).accessibilityIdentifier("geminiModelError") }
        }.catanCard().disabled(locked)
            .onDisappear { modelTask?.cancel(); modelRequestID = UUID(); loadingModels = false }
    }
    private var geminiPanel: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("2  Calibrate the board").font(.headline)
            if let image = UIImage(data: store.assets.source) {
                Button { zoomImage = PhotoPreview(data: store.assets.source) } label: {
                    Image(uiImage: image).resizable().scaledToFit().frame(maxHeight: 200).frame(maxWidth: .infinity)
                }.buttonStyle(.plain)
            }
            Text("First align the board into five horizontal rows (3–4–5–4–3). Check the grid; rotate until r0c0–r0c2 are your agreed top row. Nothing is uploaded during calibration.").font(.caption)
            HStack {
                Button(store.corners.isEmpty ? "Six manual corners" : "Corners: \(store.corners.count)/6") { manualCorners = true }
                    .buttonStyle(.bordered).accessibilityIdentifier("manualCorners")
                Button { showCornerHelp = true } label: { Image(systemName: "info.circle").frame(width: 44, height: 44) }
                    .accessibilityLabel("Manual corners guide")
            }.disabled(locked)
            Button("Calibrate board") { store.calibrateGemini() }.buttonStyle(.borderedProminent)
                .disabled(locked).accessibilityIdentifier("calibrateGemini")
            if let calibration = store.cloudCalibration {
                Picker("Preview", selection: $preview) {
                    Text("Grid").tag("Grid"); Text("Upload photo").tag("Upload photo")
                }.pickerStyle(.segmented)
                let data = preview == "Grid" ? calibration.images.overlay : calibration.images.warped
                if let image = UIImage(data: data) {
                    Button { zoomImage = PhotoPreview(data: data) } label: {
                        Image(uiImage: image).resizable().scaledToFit().frame(maxHeight: 340).frame(maxWidth: .infinity)
                    }.buttonStyle(.plain).accessibilityIdentifier("calibratedPreview")
                }
                Text("Tap to zoom. Grid labels are for your review only; the upload has no labels.").font(.caption).foregroundStyle(.secondary)
                Text("Upload: \(ByteCountFormatter.string(fromByteCount: Int64(calibration.images.warped.count), countStyle: .file)) JPEG · \(calibration.mode)").font(.caption.monospaced())
                Button("Rotate board 60° clockwise") { store.calibrateGemini(rotate: true) }
                    .buttonStyle(.bordered).disabled(locked).accessibilityIdentifier("rotateGemini")
                Toggle("The grid aligns and the top row is correct", isOn: $store.cloudOrientationConfirmed)
                    .font(.subheadline).disabled(locked).accessibilityIdentifier("cloudOrientation")
                if !calibration.warning.isEmpty { Text(calibration.warning).font(.caption).foregroundStyle(.secondary) }
            }
            Divider()
            Text("3  Recognize the calibrated board").font(.headline)
            Text("Sends only the compressed, calibrated photo to Google Gemini and uses your API quota. Check small numbers in Upload photo before sending.").font(.caption)
            Button("Send calibrated board to Gemini") { store.runGemini(apiKey: apiKey, model: model) }
                .buttonStyle(.borderedProminent)
                .disabled(locked || loadingModels || store.cloudCalibration == nil || !store.cloudOrientationConfirmed)
                .accessibilityIdentifier("sendGeminiPhoto")
            if store.cloudCalibration == nil {
                Text("Calibration is required before each new photo can be sent.").font(.caption).foregroundStyle(.secondary)
            }
            if let session = store.session {
                Text("Response time: \(session.prediction.processingSeconds, specifier: "%.1f") s").font(.caption)
                Text(session.prediction.warning).font(.caption).foregroundStyle(.secondary)
            }
        }.catanCard()
    }
    private var calibrationPanel: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("2  Calibrate and run CV").font(.headline)
            let images = ["Source": store.assets.source, "Grid": store.assets.overlay, "Terrain": store.assets.sampling]
            if store.session != nil { Picker("Preview", selection: $preview) { ForEach(["Source", "Grid", "Terrain"], id: \.self) { Text($0) } }.pickerStyle(.segmented) }
            let data = store.session == nil ? store.assets.source : images[preview, default: store.assets.source]
            if let image = UIImage(data: data) {
                Button { zoomImage = PhotoPreview(data: data) } label: { Image(uiImage: image).resizable().scaledToFit().frame(maxHeight: 280).frame(maxWidth: .infinity).clipShape(RoundedRectangle(cornerRadius: 10)) }.buttonStyle(.plain)
                Text("Tap the preview to zoom.").font(.caption).foregroundStyle(.secondary)
            }
            Toggle("Use project-board reference", isOn: $store.useReference).font(.subheadline).disabled(locked)
            Text("Enable only when the terrain arrangement matches the included reference photo. For a new arrangement, use the blue frame or manual corners.").font(.caption).foregroundStyle(.secondary)
            VStack(alignment: .leading, spacing: 10) {
                HStack {
                Button(store.corners.isEmpty ? "Six manual corners" : "Corners: \(store.corners.count)/6") { manualCorners = true }.buttonStyle(.bordered).accessibilityIdentifier("manualCorners")
                Button { showCornerHelp = true } label: {
                    Image(systemName: "info.circle").font(.title3).frame(width: 44, height: 44)
                }.accessibilityLabel("Manual corners guide").accessibilityIdentifier("cornerHelp")
                Spacer(minLength: 0)
                }
                Button("Run CV") { store.run() }.buttonStyle(.borderedProminent).tint(CatanTheme.red).foregroundStyle(.white).accessibilityIdentifier("runCV")
            }.disabled(locked)
            if let prediction = store.session?.prediction {
                Text("\(prediction.calibrationMode) · \(prediction.processingSeconds, specifier: "%.1f") s · fit residual \(prediction.fitResidual, specifier: "%.2f") px").font(.caption.monospaced())
                Text("Fit residual is an internal alignment diagnostic, not measured accuracy.").font(.caption).foregroundStyle(.secondary)
                if !prediction.warning.isEmpty { Text(prediction.warning).font(.caption).foregroundStyle(CatanTheme.accent) }
            }
        }.catanCard()
    }
    private func editorPanel(_ session: BoardSession) -> some View {
        let issues = session.issuesForConfirmation(reviewAll: gemini)
        return VStack(alignment: .leading, spacing: 14) {
            HStack { Text(gemini ? "4  Review the board" : "3  Review the board").font(.headline); Spacer(); Text("Revision \(session.revision)").font(.caption).foregroundStyle(.secondary) }
            Text(gemini ? "Check all terrain, numbers and the Robber against the photo. If everything is correct, tap Confirm board. Open a hex only when it needs a correction." : "Tap a hex to compare its photo crop and correct terrain, number, or Robber placement. Orange outlines still need review.").font(.caption).foregroundStyle(.secondary)
            HexBoard(session: session) { selectedTile = $0 }.disabled(locked)
            HStack {
                Button("Undo") { store.update { $0.undo() } }.disabled(session.history.isEmpty)
                Spacer()
                Button("Reset") { showReset = true }
            }.font(.subheadline)
            Toggle("I verified the top row and physical orientation", isOn: Binding(
                get: { store.session?.draft.orientationConfirmed ?? false },
                set: { value in store.update { $0.change { $0.orientationConfirmed = value } } }
            )).font(.subheadline)
            Text(gemini ? "Compare the calibrated photo with the grid. Confirm that r0c0–r0c2 represent the agreed physical top row. Older drafts without a calibrated photo should be calibrated and recognized again." : "Use the grid preview and r0c0–r0c2 as the agreed top row. A regular sea frame alone cannot establish the physical starting corner.").font(.caption).foregroundStyle(.secondary)
            if gemini {
                Text("Confirm board means you have checked the entire board, including the Robber. You do not need to open each hex.")
                    .font(.caption).foregroundStyle(.secondary)
            } else {
                Button("I checked every tile against the photo") { store.update { $0.change { state in for i in state.tiles.indices { state.tiles[i].reviewed = true } } } }
                    .font(.subheadline).buttonStyle(.bordered)
            }
            if !issues.isEmpty {
                VStack(alignment: .leading, spacing: 6) {
                    Text("Before confirmation").font(.subheadline.bold())
                    ForEach(issues, id: \.self) { Text("• " + $0).font(.caption) }
                }.foregroundStyle(.secondary)
            }
            HStack {
                Button(session.isConfirmed ? "Confirmed" : "Confirm board") {
                    if !issues.isEmpty {
                        confirmationIssues = issues.joined(separator: "\n\n")
                    } else {
                        store.confirm(reviewAll: gemini)
                        if let confirmed = store.session, confirmed.isConfirmed { showExport(confirmed) }
                    }
                }
                    .buttonStyle(.borderedProminent).disabled(session.isConfirmed).accessibilityIdentifier("confirmBoard")
                Button("View JSON") { showExport(session) }.buttonStyle(.bordered).disabled(!session.isConfirmed).accessibilityIdentifier("viewJSON")
            }
            Text("Confirm to preview your board_config_v1 JSON, name the file, and open the iOS share sheet.").font(.caption).foregroundStyle(.secondary)
        }.catanCard().disabled(locked)
    }
}

struct ZoomableImage: UIViewRepresentable {
    let image: UIImage
    func makeCoordinator() -> Coordinator { Coordinator() }
    func makeUIView(context: Context) -> UIScrollView {
        let scroll = UIScrollView(); scroll.minimumZoomScale = 1; scroll.maximumZoomScale = 6
        scroll.delegate = context.coordinator
        let view = UIImageView(image: image); view.contentMode = .scaleAspectFit; view.translatesAutoresizingMaskIntoConstraints = false
        scroll.addSubview(view); context.coordinator.imageView = view
        NSLayoutConstraint.activate([
            view.leadingAnchor.constraint(equalTo: scroll.contentLayoutGuide.leadingAnchor),
            view.trailingAnchor.constraint(equalTo: scroll.contentLayoutGuide.trailingAnchor),
            view.topAnchor.constraint(equalTo: scroll.contentLayoutGuide.topAnchor),
            view.bottomAnchor.constraint(equalTo: scroll.contentLayoutGuide.bottomAnchor),
            view.widthAnchor.constraint(equalTo: scroll.frameLayoutGuide.widthAnchor),
            view.heightAnchor.constraint(equalTo: scroll.frameLayoutGuide.heightAnchor)
        ]); return scroll
    }
    func updateUIView(_ uiView: UIScrollView, context: Context) {}
    final class Coordinator: NSObject, UIScrollViewDelegate {
        weak var imageView: UIImageView?
        func viewForZooming(in scrollView: UIScrollView) -> UIView? { imageView }
    }
}

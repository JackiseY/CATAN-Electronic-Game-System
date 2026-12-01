import SwiftUI

extension Terrain {
    var color: Color {
        switch self {
        case .forest: Color(red: 0.15, green: 0.33, blue: 0.25)
        case .pasture: Color(red: 0.48, green: 0.62, blue: 0.35)
        case .fields: Color(red: 0.84, green: 0.67, blue: 0.30)
        case .hills: Color(red: 0.67, green: 0.36, blue: 0.27)
        case .mountains: Color(red: 0.43, green: 0.48, blue: 0.52)
        case .desert: Color(red: 0.78, green: 0.68, blue: 0.50)
        }
    }
    var ink: Color { self == .forest || self == .hills || self == .mountains ? .white : .black }
}
struct Hexagon: Shape {
    func path(in rect: CGRect) -> Path {
        Path { path in
            for i in 0..<6 {
                let angle = Double(i * 60 - 90) * .pi / 180
                let p = CGPoint(x: rect.midX + cos(angle) * rect.width / sqrt(3), y: rect.midY + sin(angle) * rect.height / 2)
                if i == 0 { path.move(to: p) } else { path.addLine(to: p) }
            }
            path.closeSubpath()
        }
    }
}
struct HexBoard: View {
    let session: BoardSession
    var select: (TileDraft) -> Void
    var body: some View {
        GeometryReader { geometry in
            let unit = geometry.size.width / 5
            let radius = unit / sqrt(3)
            ZStack {
                ForEach(session.draft.tiles) { tile in
                    if let p = session.prediction.tiles.first(where: { $0.id == tile.id }) {
                        let x = geometry.size.width / 2 + (Double(p.col) - Double(BoardSession.rows[p.row] - 1) / 2) * unit
                        let y = radius + Double(p.row) * 1.5 * radius
                        Button { select(tile) } label: {
                            ZStack {
                                Hexagon().fill(tile.terrain?.color ?? Color.gray.opacity(0.2))
                                Hexagon().strokeBorderFallback(tile.reviewed ? .white.opacity(0.8) : .orange, width: tile.reviewed ? 1 : 2)
                                VStack(spacing: 0) {
                                    Text(tile.id).font(.system(size: 8, weight: .medium, design: .monospaced))
                                    Text(tile.terrain?.title ?? "Unknown").font(.system(size: 8, weight: .medium)).lineLimit(1).minimumScaleFactor(0.7)
                                    Text(tile.number.map(String.init) ?? (tile.terrain == .desert ? "—" : "?"))
                                        .font(.system(size: 18, weight: .bold, design: .rounded))
                                    Text(tile.pips > 0 ? String(repeating: "•", count: tile.pips) : " ").font(.system(size: 8, weight: .bold))
                                    if session.draft.robberTileID == tile.id {
                                        Text("Robber").font(.system(size: 8, weight: .bold)).padding(.horizontal, 3).background(.black).foregroundStyle(.white).clipShape(Capsule())
                                    }
                                }.foregroundStyle(tile.terrain?.ink ?? .primary)
                            }.frame(width: unit - 3, height: 2 * radius - 3).contentShape(Hexagon())
                        }.buttonStyle(.plain)
                            .accessibilityLabel("\(tile.id), \(tile.terrain?.title ?? "unknown terrain"), number \(tile.number.map(String.init) ?? "unknown"), \(session.draft.robberTileID == tile.id ? "Robber" : "no Robber"), \(tile.reviewed ? "reviewed" : "needs review")")
                            .accessibilityIdentifier(tile.id)
                            .position(x: x, y: y)
                    }
                }
            }
        }.aspectRatio(5 * sqrt(3) / 8, contentMode: .fit)
    }
}
private extension Shape {
    func strokeBorderFallback(_ color: Color, width: CGFloat) -> some View { stroke(color, lineWidth: width) }
}

struct TileEditor: View {
    @Environment(\.dismiss) private var dismiss
    @State var tile: TileDraft
    @State var robber: Bool
    @State private var showPhotoDetail = false
    let prediction: Prediction
    let warped: Data
    let source: Data
    let gemini: Bool
    var save: (TileDraft, Bool) -> Void
    private var crop: UIImage? {
        if gemini { return UIImage(data: warped.isEmpty ? source : warped) }
        guard let image = UIImage(data: warped)?.cgImage else { return nil }
        let cx = 550 + (Double(prediction.col) - Double(BoardSession.rows[prediction.row] - 1) / 2) * sqrt(3) * 90
        let cy = 550 + Double(prediction.row - 2) * 135
        guard let cropped = image.cropping(to: CGRect(x: cx - 90, y: cy - 90, width: 180, height: 180)) else { return nil }
        return UIImage(cgImage: cropped)
    }
    var body: some View {
        NavigationStack {
            Form {
                Section("Photograph") {
                    if let crop {
                        Button { showPhotoDetail = true } label: {
                            Image(uiImage: crop).resizable().scaledToFit().frame(maxHeight: 260).frame(maxWidth: .infinity)
                        }.buttonStyle(.plain).accessibilityIdentifier("tilePhotoDetail")
                        Text("Tap the photo to enlarge. Pinch to zoom and drag to move.").font(.caption).foregroundStyle(.secondary)
                    }
                    Text("\(gemini ? "Gemini" : "CV"): \(prediction.terrain?.title ?? "unknown"), number \(prediction.number.map(String.init) ?? "unknown")").font(.subheadline)
                    if prediction.possibleOcclusion { Text("Possible occlusion. Check whether this is the Robber; no hidden number was inferred.").foregroundStyle(.orange) }
                    if prediction.number == nil, let candidate = prediction.candidateNumber {
                        Text("Uncertain candidate: \(candidate). This was not accepted as a prediction.").font(.caption)
                    }
                    if !gemini { Text("Similarity scores: terrain \(prediction.terrainScore, specifier: "%.2f"), number \(prediction.numberScore, specifier: "%.2f"). These are not probabilities.").font(.caption).foregroundStyle(.secondary) }
                    if gemini { Text("Whole board shown; no tile segmentation. Use the five rows (3–4–5–4–3) to locate the selected hex. Row and column IDs start at zero.").font(.caption).foregroundStyle(.secondary) }
                }
                Section("Correct this tile") {
                    Picker("Terrain", selection: $tile.terrain) {
                        Text("Unknown").tag(nil as Terrain?)
                        ForEach(Terrain.allCases) { Text($0.title).tag(Optional($0)) }
                    }.accessibilityIdentifier("terrainPicker")
                    Text("Number").font(.subheadline.bold())
                    LazyVGrid(columns: Array(repeating: GridItem(.flexible()), count: 5), spacing: 8) {
                        ForEach(TileDraft.numbers, id: \.self) { number in
                            Button { tile.number = number } label: {
                                Text(String(number)).font(.headline).frame(maxWidth: .infinity, minHeight: 44)
                                    .background(tile.number == number ? CatanTheme.gold : Color.secondary.opacity(0.12))
                                    .foregroundStyle(tile.number == number ? CatanTheme.ink : .primary)
                                    .clipShape(RoundedRectangle(cornerRadius: 10))
                            }.buttonStyle(.plain).accessibilityIdentifier("numberChoice\(number)")
                                .accessibilityLabel("Number \(number)").accessibilityAddTraits(tile.number == number ? .isSelected : [])
                        }
                    }
                    Button { tile.number = nil } label: {
                        Label("No number / Unknown", systemImage: tile.number == nil ? "checkmark.circle.fill" : "circle")
                    }.buttonStyle(.borderless).accessibilityIdentifier("clearNumber")
                    if let issue = tile.correctionIssue {
                        Text(issue).font(.caption).foregroundStyle(CatanTheme.accent).accessibilityIdentifier("tileCorrectionIssue")
                    }
                    if tile.pips > 0 { Text("\(String(repeating: "•", count: tile.pips))   \(tile.pips)/36 dice outcomes") }
                    Toggle("Robber is on this tile", isOn: $robber)
                    Text("Robber placement does not change terrain or the underlying number.").font(.caption).foregroundStyle(.secondary)
                }
            }.scrollContentBackground(.hidden).background(CatanTheme.canvas).navigationTitle(tile.id).navigationBarTitleDisplayMode(.inline)
                .fullScreenCover(isPresented: $showPhotoDetail) {
                    NavigationStack {
                        if let crop {
                            ZoomableImage(image: crop).ignoresSafeArea(edges: .bottom)
                                .navigationTitle(gemini ? "Whole board · " + tile.id : tile.id)
                                .navigationBarTitleDisplayMode(.inline)
                                .toolbar { Button("Done") { showPhotoDetail = false } }
                        }
                    }
                }
                .toolbar {
                    ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                    ToolbarItem(placement: .confirmationAction) {
                        Button("Save & review") { tile.reviewed = true; save(tile, robber); dismiss() }
                            .accessibilityIdentifier("saveTile").disabled(tile.correctionIssue != nil)
                    }
                }
        }
    }
}

struct CornerEditor: View {
    @Environment(\.dismiss) private var dismiss
    let source: Data
    @Binding var points: [CGPoint]
    @State private var showHelp = false
    var body: some View {
        NavigationStack {
            VStack(spacing: 16) {
                Text("Tap the six sea-frame corners clockwise. Start at the physical corner that should become the top-left anchor (0), then top-right (1), right (2), bottom-right (3), bottom-left (4), left (5).")
                    .font(.subheadline).padding(.horizontal)
                Text("\(points.count)/6 corners selected").font(.headline)
                if let image = UIImage(data: source) {
                    GeometryReader { geometry in
                        let mapping = PhotoCoordinates(image: image.size, canvas: geometry.size)
                        let rect = mapping.imageRect
                        ZStack(alignment: .topLeading) {
                            Color.clear
                            Image(uiImage: image).resizable().frame(width: rect.width, height: rect.height)
                                .position(x: rect.midX, y: rect.midY)
                            Path { path in
                                let displayed = points.map { mapping.displayPoint($0) }
                                path.addLines(displayed)
                                if displayed.count == 6 { path.closeSubpath() }
                            }.stroke(CatanTheme.gold, lineWidth: 2)
                            ForEach(Array(points.enumerated()), id: \.offset) { i, p in
                                let location = mapping.displayPoint(p)
                                ZStack {
                                    Circle().stroke(.red, lineWidth: 2).frame(width: 8, height: 8)
                                    Text(String(i)).font(.system(size: 15, weight: .bold)).foregroundStyle(.white)
                                        .frame(width: 24, height: 24).background(.black).clipShape(Circle()).offset(y: -20)
                                }.position(location)
                            }
                        }.frame(width: geometry.size.width, height: geometry.size.height)
                            .contentShape(Rectangle()).accessibilityIdentifier("cornerCanvas")
                            .onTapGesture { location in
                                guard points.count < 6, let point = mapping.normalizedPoint(location) else { return }
                                points.append(point)
                            }

                    }
                }
                HStack {
                    Button("Undo corner") { if !points.isEmpty { points.removeLast() } }.disabled(points.isEmpty)
                    Spacer()
                    Button("Clear all") { points = [] }.disabled(points.isEmpty)
                }.padding()
                Text("Use visible corners only. If corners are clipped, import another photo or use the matching project reference.").font(.caption).foregroundStyle(.secondary).padding()
            }.background(CatanTheme.canvas).navigationTitle("Manual calibration").navigationBarTitleDisplayMode(.inline)
                .sheet(isPresented: $showHelp) { CornerHelpView() }
                .toolbar {
                    ToolbarItem(placement: .topBarLeading) { Button { showHelp = true } label: { Image(systemName: "info.circle") }.accessibilityLabel("Manual corners guide") }
                    ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() }.accessibilityIdentifier("finishCorners") }
                }
    }
}
}

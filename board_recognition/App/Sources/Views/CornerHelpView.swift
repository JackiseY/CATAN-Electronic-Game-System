import SwiftUI

struct CornerHelpView: View {
    @Environment(\.dismiss) private var dismiss
    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 20) {
                    Text("Choose the six outer corners").font(.title2.bold())
                    Text("Use this when automatic calibration cannot align the board. Select the outer blue sea frame, not the land hexes or harbor labels.")
                    CornerOrderDiagram().frame(height: 190).accessibilityLabel("Clockwise order: 0 top left, 1 top right, 2 right, 3 bottom right, 4 bottom left, 5 left.")
                    instruction("1", "Orient the board", "Decide which physical side is the top. Start at its top-left outer corner.")
                    instruction("2", "Tap clockwise", "Tap corners 0, 1, 2, 3, 4, then 5. Place each red marker where two straight outer edges meet. Do not tap the middle of an edge.")
                    instruction("3", "Check all six points", "Use Undo corner for the last point, or Clear all to restart. Do not guess a corner outside the photo.")
                    instruction("4", "Run and review", "Tap Done, then Run CV. Check that the Grid preview follows the land hexes. If it is shifted, clear the points and try again. Confirm the top row before reviewing.")
                    Label("Include all land hexes and harbors. If information is cut off, take a new photo with space around the board.", systemImage: "viewfinder").font(.subheadline)
                }.padding(22)
            }.background(CatanTheme.canvas).navigationTitle("Manual corners guide").navigationBarTitleDisplayMode(.inline)
                .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() }.accessibilityIdentifier("closeCornerHelp") } }
        }.tint(CatanTheme.accent)
    }
    private func instruction(_ number: String, _ title: String, _ detail: String) -> some View {
        HStack(alignment: .top, spacing: 12) {
            Text(number).font(.headline).foregroundStyle(CatanTheme.ink).frame(width: 30, height: 30).background(CatanTheme.gold).clipShape(Circle())
            VStack(alignment: .leading, spacing: 5) { Text(title).font(.headline); Text(detail).font(.subheadline).foregroundStyle(.secondary) }
        }
    }
}
private struct CornerOrderDiagram: View {
    var body: some View {
        GeometryReader { g in
            let radius = min(g.size.width / 2 - 25, g.size.height / 2 - 22)
            let center = CGPoint(x: g.size.width / 2, y: g.size.height / 2)
            let points = [240.0,300,0,60,120,180].map { a in
                CGPoint(x: center.x + radius * cos(a * .pi / 180), y: center.y + radius * sin(a * .pi / 180))
            }
            ZStack {
                Path { p in p.addLines(points); p.closeSubpath() }.stroke(CatanTheme.red, lineWidth: 3)
                Text("CLOCKWISE").font(.caption.bold()).position(center)
                ForEach(0..<6, id: \.self) { i in
                    Text("\(i)").font(.headline).foregroundStyle(CatanTheme.ink).frame(width: 32, height: 32)
                        .background(CatanTheme.gold).clipShape(Circle()).position(points[i])
                }
            }
        }.accessibilityHidden(true)
    }
}

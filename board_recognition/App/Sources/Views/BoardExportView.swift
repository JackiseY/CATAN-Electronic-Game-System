import SwiftUI
import UIKit

struct BoardExportView: View {
    @Environment(\.dismiss) private var dismiss
    let export: ConfirmedBoardExport
    @State private var naming = false
    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 16) {
                    Label("Confirmed revision \(export.revision)", systemImage: "checkmark.seal.fill").font(.headline)
                    Text("This is the JSON file that will be shared. It contains your reviewed terrain, numbers, board orientation and Robber position.").font(.subheadline)
                    Text(export.text).font(.system(.caption, design: .monospaced)).textSelection(.enabled)
                        .frame(maxWidth: .infinity, alignment: .leading).padding().background(.background)
                        .clipShape(RoundedRectangle(cornerRadius: 12)).accessibilityIdentifier("jsonContents")
                }.padding(20)
            }.background(CatanTheme.canvas).navigationTitle("Confirmed board JSON").navigationBarTitleDisplayMode(.inline)
                .safeAreaInset(edge: .bottom) {
                    VStack(spacing: 10) {
                    NavigationLink("Send to board via Bluetooth") { BoardBluetoothView(export: export) }
                        .buttonStyle(.borderedProminent)
                    Button("Name the file and export") { naming = true }
                        .buttonStyle(.borderedProminent).frame(maxWidth: .infinity).padding().background(CatanTheme.canvas)
                        .accessibilityIdentifier("nameAndExport")
                    }
                }
                .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
                .navigationDestination(isPresented: $naming) { ExportNameView(export: export) { naming = false } }
        }.tint(CatanTheme.accent)
    }
}

private struct SharedJSONFile: Identifiable {
    let id = UUID()
    let url: URL
}
private struct ExportNameView: View {
    let export: ConfirmedBoardExport
    var back: () -> Void
    @State private var name = "catan_board"
    @State private var file: SharedJSONFile?
    @State private var error: String?
    @FocusState private var editingName: Bool
    var body: some View {
        Form {
            Section("File name") {
                TextField("catan_board", text: $name).textInputAutocapitalization(.never).autocorrectionDisabled()
                    .focused($editingName).submitLabel(.done).onSubmit { editingName = false }.accessibilityIdentifier("exportFilename")
                Text("The .json extension is added automatically.").font(.caption).foregroundStyle(.secondary)
            }
            Section {
                Text("Export opens the iOS share sheet. Share the JSON file using an available app, AirDrop, or Save to Files.")
                Text("To send directly to ESP32, return to the JSON preview and choose Send to board via Bluetooth.").font(.caption).foregroundStyle(.secondary)
            }
            if let error { Section { Text(error).foregroundStyle(CatanTheme.accent).accessibilityIdentifier("exportError") } }
            Section {
                HStack {
                    Button("Back") { back() }.accessibilityIdentifier("exportBack")
                    Spacer()
                    Button("Export") {
                        editingName = false
                        do { file = SharedJSONFile(url: try export.write(named: name)); error = nil }
                        catch { self.error = error.localizedDescription }
                    }.buttonStyle(.borderedProminent).accessibilityIdentifier("shareJSON")
                }
            }
        }.scrollContentBackground(.hidden).background(CatanTheme.canvas)
            .navigationTitle("Name JSON file").navigationBarTitleDisplayMode(.inline).navigationBarBackButtonHidden(true)
            .sheet(item: $file) { shared in
                JSONShareSheet(url: shared.url) { failure in
                    if let failure { error = failure }
                    file = nil
                }
            }
    }
}

struct JSONShareSheet: UIViewControllerRepresentable {
    let url: URL
    var completion: (String?) -> Void
    func makeUIViewController(context: Context) -> UIActivityViewController {
        // Pass the file URL, not JSON text, so recipients receive an attachment.
        let controller = UIActivityViewController(activityItems: [url], applicationActivities: nil)
        controller.completionWithItemsHandler = { _, _, _, error in completion(error?.localizedDescription) }
        return controller
    }
    func updateUIViewController(_ controller: UIActivityViewController, context: Context) {}
}

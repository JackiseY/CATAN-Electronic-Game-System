import SwiftUI

struct BoardBluetoothView: View {
    let export: ConfirmedBoardExport
    @StateObject private var bluetooth = BoardBluetooth()
    @State private var slot = 0
    var body: some View {
        Form {
            Section("1  Connect to your board") {
                Button(bluetooth.scanning ? "Scanning…" : "Scan for CATAN boards") { bluetooth.scan() }
                    .disabled(bluetooth.busy || bluetooth.scanning)
                ForEach(bluetooth.devices) { device in
                    Button { bluetooth.connect(device) } label: {
                        VStack(alignment: .leading) {
                            Text(device.name)
                            Text(device.id.uuidString.suffix(8)).font(.caption).foregroundStyle(.secondary)
                        }
                    }.disabled(bluetooth.busy || bluetooth.ready)
                }
            }
            Section("2  Save confirmed JSON to SD") {
                Picker("Destination", selection: $slot) {
                    ForEach(0..<3) { Text("SD slot \($0 + 1)").tag($0) }
                }.disabled(bluetooth.busy)
                Text("Sending replaces the selected slot's current board. It does not replace an active game. The previous JSON generation is retained for recovery.").font(.caption)
                Button("Send to SD slot \(slot + 1)") { bluetooth.send(export.data, to: slot) }
                    .buttonStyle(.borderedProminent).disabled(!bluetooth.ready || bluetooth.busy)
                if bluetooth.busy { ProgressView(value: bluetooth.progress) }
            }
            Section("Transfer status") {
                Label(bluetooth.message, systemImage: bluetooth.saved ? "checkmark.seal.fill" : "antenna.radiowaves.left.and.right")
                if bluetooth.ready || bluetooth.busy { Button("Disconnect") { bluetooth.cancel() } }
            }
            Section("3  Load on the S3 display") {
                Text("Start Game → SD slot 1–3 → Load / Reload → check the board → Confirm Board.")
                Text("The JSON includes terrain, number tokens and Robber. Harbor locations are not included; imported boards use standard 4:1 bank trading.").font(.caption)
                Text("Keep Catan open while sending. BLE needs the updated WROOM and S3 firmware and a mounted SD card. No USB connection is required.").font(.caption)
            }
        }.scrollContentBackground(.hidden).background(CatanTheme.canvas)
            .navigationTitle("Send to board").navigationBarTitleDisplayMode(.inline)
            .onDisappear { bluetooth.disconnect() }
    }
}

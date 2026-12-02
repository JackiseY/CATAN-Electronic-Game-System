import Foundation
import Combine
import CoreBluetooth

/// Main-queue CoreBluetooth client. A GATT write acknowledgment means only
/// that a packet arrived; success requires the firmware's verified SD receipt.
final class BoardBluetooth: NSObject, ObservableObject, CBCentralManagerDelegate, CBPeripheralDelegate {
    struct Device: Identifiable {
        let peripheral: CBPeripheral
        var id: UUID { peripheral.identifier }
        var name: String { peripheral.name ?? "CATAN Board" }
    }
    @Published private(set) var devices: [Device] = []
    @Published private(set) var message = "Scan for your CATAN board."
    @Published private(set) var ready = false
    @Published private(set) var busy = false
    @Published private(set) var scanning = false
    @Published private(set) var progress = 0.0
    @Published private(set) var saved = false
    private var central: CBCentralManager!
    private var peer: CBPeripheral?
    private var upload: CBCharacteristic?
    private var status: CBCharacteristic?
    private var timeout: Timer?
    private var polling: Timer?
    private var scanRequested = false
    private var payload = Data()
    private var slot = 0
    private var offset = 0
    private var chunkLength = 0
    private enum Phase { case idle, begin, awaitingBegin, data, commit, saving }
    private var phase = Phase.idle

    override init() {
        super.init()
        // Instantiate lazily when the Bluetooth screen opens, not at app launch.
        central = CBCentralManager(delegate: self, queue: .main)
    }
    private func armTimeout(_ seconds: TimeInterval, _ text: String) {
        timeout?.invalidate()
        timeout = Timer.scheduledTimer(withTimeInterval: seconds, repeats: false) { [weak self] _ in self?.fail(text) }
    }
    func scan() {
        disconnect()
        devices = []; saved = false; scanRequested = true
        if central.state == .poweredOn { startScan() }
        else { centralManagerDidUpdateState(central) }
    }
    private func startScan() {
        scanRequested = false; scanning = true; message = "Looking for CATAN boards…"
        central.scanForPeripherals(withServices: [CBUUID(string: BoardTransfer.service)])
        timeout = Timer.scheduledTimer(withTimeInterval: 12, repeats: false) { [weak self] _ in
            guard let self else { return }
            self.central.stopScan(); self.scanning = false
            self.message = self.devices.isEmpty ? "No board found. Power the WROOM and install the updated BLE firmware." : "Choose your board."
        }
    }
    func connect(_ device: Device) {
        timeout?.invalidate(); central.stopScan(); scanning = false
        peer = device.peripheral; peer?.delegate = self
        busy = true; message = "Connecting to \(device.name)…"
        armTimeout(20, "Connection timed out. Check board power and try again.")
        central.connect(device.peripheral)
    }
    func send(_ data: Data, to selectedSlot: Int) {
        guard ready, !busy, let peer, let upload else { return }
        do {
            let begin = try BoardTransfer.begin(data: data, slot: selectedSlot)
            guard peer.maximumWriteValueLength(for: .withResponse) >= begin.count else {
                throw BoardError.invalid("This Bluetooth connection cannot send the transfer header.")
            }
            payload = data; slot = selectedSlot; offset = 0; saved = false; progress = 0
            busy = true; phase = .begin; message = "Preparing SD slot \(slot + 1)…"
            armTimeout(60, "Transfer timed out. The save status is unknown; reload the SD slot before retrying.")
            peer.writeValue(begin, for: upload, type: .withResponse)
        } catch { fail(error.localizedDescription) }
    }
    func disconnect() {
        timeout?.invalidate(); polling?.invalidate(); timeout = nil; polling = nil
        central?.stopScan(); scanning = false; scanRequested = false
        if let peer { central?.cancelPeripheralConnection(peer) }
        peer = nil; upload = nil; status = nil; ready = false; busy = false; phase = .idle
        payload = Data()
    }
    func cancel() {
        let saving = phase == .saving || phase == .commit
        disconnect()
        message = saving ? "Disconnected. A commit already received by the board may still finish; reload the SD slot to check." : "Disconnected. No partial JSON is activated."
    }
    private func fail(_ text: String) { disconnect(); saved = false; message = text }
    func centralManagerDidUpdateState(_ central: CBCentralManager) {
        switch central.state {
        case .poweredOn:
            if scanRequested { startScan() }
        case .unauthorized: fail("Allow Bluetooth for Catan in iPhone Settings → Privacy & Security → Bluetooth.")
        case .poweredOff: fail("Turn on Bluetooth in iPhone Settings, then scan again.")
        case .unsupported: fail("Bluetooth requires a real iPhone; this environment does not support BLE.")
        case .resetting: fail("Bluetooth is restarting. Scan again in a moment.")
        default: message = "Waiting for Bluetooth…"
        }
    }
    func centralManager(_ central: CBCentralManager, didDiscover peripheral: CBPeripheral, advertisementData: [String: Any], rssi RSSI: NSNumber) {
        guard !devices.contains(where: { $0.id == peripheral.identifier }) else { return }
        devices.append(Device(peripheral: peripheral)); message = "Choose your board."
    }
    func centralManager(_ central: CBCentralManager, didConnect peripheral: CBPeripheral) {
        guard peer === peripheral else { return }
        peripheral.discoverServices([CBUUID(string: BoardTransfer.service)])
    }
    func centralManager(_ central: CBCentralManager, didFailToConnect peripheral: CBPeripheral, error: Error?) {
        guard peer === peripheral else { return }; fail("Could not connect. \(error?.localizedDescription ?? "Try again.")")
    }
    func centralManager(_ central: CBCentralManager, didDisconnectPeripheral peripheral: CBPeripheral, error: Error?) {
        guard peer === peripheral else { return }
        fail(busy ? "Connection lost. Reload the SD slot to check whether the save completed before retrying." : "Board disconnected. Scan to reconnect.")
    }
    func peripheral(_ peripheral: CBPeripheral, didDiscoverServices error: Error?) {
        guard peer === peripheral else { return }
        guard error == nil, let service = peripheral.services?.first(where: { $0.uuid == CBUUID(string: BoardTransfer.service) }) else { fail("CATAN service unavailable. Update WROOM firmware."); return }
        peripheral.discoverCharacteristics([CBUUID(string: BoardTransfer.upload), CBUUID(string: BoardTransfer.status)], for: service)
    }
    func peripheral(_ peripheral: CBPeripheral, didDiscoverCharacteristicsFor service: CBService, error: Error?) {
        guard peer === peripheral else { return }
        upload = service.characteristics?.first { $0.uuid == CBUUID(string: BoardTransfer.upload) }
        status = service.characteristics?.first { $0.uuid == CBUUID(string: BoardTransfer.status) }
        guard error == nil, let upload, upload.properties.contains(.write), let status, status.properties.contains(.read), status.properties.contains(.notify) else {
            fail("This WROOM has older board firmware. Install the JSON v1 firmware before sending."); return
        }
        peripheral.setNotifyValue(true, for: status)
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateNotificationStateFor characteristic: CBCharacteristic, error: Error?) {
        guard peer === peripheral, characteristic === status else { return }
        guard error == nil, characteristic.isNotifying else { fail("Could not enable save acknowledgments."); return }
        timeout?.invalidate(); ready = true; busy = false; message = "Connected. Choose an SD slot and send."
    }
    private func sendChunk() {
        guard let peer, let upload else { return }
        do {
            if offset == payload.count {
                phase = .commit; message = "Saving and verifying on SD…"
                peer.writeValue(Data([3]), for: upload, type: .withResponse)
            } else {
                let packet = try BoardTransfer.chunk(data: payload, offset: offset, maximumWriteLength: peer.maximumWriteValueLength(for: .withResponse))
                chunkLength = packet.count - 3; phase = .data
                peer.writeValue(packet, for: upload, type: .withResponse)
            }
        } catch { fail(error.localizedDescription) }
    }
    func peripheral(_ peripheral: CBPeripheral, didWriteValueFor characteristic: CBCharacteristic, error: Error?) {
        guard peer === peripheral, characteristic === upload else { return }
        guard error == nil else { fail("Board rejected a packet. Check SD READY, reconnect and send again."); return }
        switch phase {
        case .begin:
            phase = .awaitingBegin
            if let status { peripheral.readValue(for: status) }
        case .data:
            offset += chunkLength; progress = Double(offset) / Double(payload.count)
            message = "Sending JSON: \(offset) / \(payload.count) bytes"; sendChunk()
        case .commit:
            phase = .saving
            if let status { peripheral.readValue(for: status) }
            // Read-back also handles a lost notification without resending data.
            polling = Timer.scheduledTimer(withTimeInterval: 0.6, repeats: true) { [weak self] _ in
                guard let self, self.phase == .saving, let peer = self.peer, let status = self.status else { return }
                peer.readValue(for: status)
            }
        default: break
        }
    }
    func peripheral(_ peripheral: CBPeripheral, didUpdateValueFor characteristic: CBCharacteristic, error: Error?) {
        guard peer === peripheral, characteristic === status, busy else { return }
        do {
            guard error == nil, let value = characteristic.value else { throw BoardError.invalid("Could not read the SD save status.") }
            let receipt = try BoardTransfer.Receipt(value)
            guard receipt.slot == slot, receipt.expected == payload.count, receipt.hash == BoardTransfer.hash(payload) else { return }
            if receipt.state == 4 { fail(receipt.failure); return }
            if phase == .awaitingBegin, receipt.state == 1 { sendChunk() }
            if phase == .saving, receipt.state == 3, receipt.received == payload.count, receipt.generation > 0 {
                timeout?.invalidate(); polling?.invalidate(); phase = .idle; busy = false; saved = true; progress = 1
                message = "Saved and verified in SD slot \(slot + 1) (revision \(receipt.generation)). On the S3 choose Start Game → SD slot \(slot + 1), load it and confirm the board."
            }
        } catch { fail(error.localizedDescription) }
    }
}

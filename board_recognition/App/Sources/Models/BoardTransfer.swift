import Foundation

/// Versioned transfer of the unchanged, confirmed board_config_v1 JSON bytes.
/// All multibyte fields use little endian; the FNV-1a digest detects truncation
/// and corruption, and is not an authentication mechanism.
enum BoardTransfer {
    static let service = "CA000000-0000-0000-0000-000000000001"
    static let upload = "CA000000-0000-0000-0000-000000000003"
    static let status = "CA000000-0000-0000-0000-000000000004"
    static func hash(_ data: Data) -> UInt32 {
        data.reduce(2_166_136_261) { ($0 ^ UInt32($1)) &* 16_777_619 }
    }
    static func little(_ value: UInt32, count: Int) -> [UInt8] {
        (0..<count).map { UInt8(truncatingIfNeeded: value >> ($0 * 8)) }
    }
    static func begin(data: Data, slot: Int) throws -> Data {
        guard (0..<3).contains(slot), !data.isEmpty, data.count <= 8192 else {
            throw BoardError.invalid("Choose SD slot 1–3 and a board JSON smaller than 8 KiB.")
        }
        return Data([1, UInt8(slot)] + little(UInt32(data.count), count: 2) + little(hash(data), count: 4))
    }
    static func chunk(data: Data, offset: Int, maximumWriteLength: Int) throws -> Data {
        guard data.count <= 8192, offset >= 0, offset < data.count, maximumWriteLength >= 4 else {
            throw BoardError.invalid("Invalid Bluetooth packet size or offset.")
        }
        let count = min(data.count - offset, min(maximumWriteLength, 244) - 3)
        return Data([2] + little(UInt32(offset), count: 2)) + data.subdata(in: offset..<(offset + count))
    }
    struct Receipt {
        let state: UInt8
        let slot: Int
        let error: UInt8
        let received: Int
        let expected: Int
        let hash: UInt32
        let generation: UInt32
        init(_ data: Data) throws {
            let b = [UInt8](data)
            guard b.count == 16, b[0] == 1, b[1] <= 4 else {
                throw BoardError.invalid("The board firmware does not support JSON transfer v1. Update both controllers.")
            }
            func integer(_ start: Int, _ count: Int) -> UInt32 {
                (0..<count).reduce(0) { $0 | (UInt32(b[start + $1]) << ($1 * 8)) }
            }
            state = b[1]; slot = Int(b[2]); error = b[3]
            received = Int(integer(4, 2)); expected = Int(integer(6, 2))
            hash = integer(8, 4); generation = integer(12, 4)
        }
        var failure: String {
            switch error {
            case 2: return "The board rejected the JSON size or packet order. Reconnect and send again."
            case 3: return "The received JSON checksum did not match. Send again."
            case 4: return "The board JSON failed validation. Check terrain, numbers, orientation and Robber."
            case 5: return "The SD card could not save and verify this board. Check SD READY on the display."
            case 6: return "The board is still saving. Wait before sending again."
            default: return "The transfer was interrupted or rejected. Reconnect and send again."
            }
        }
    }
}

import XCTest
@testable import BoardRecognition
final class BoardTransferTests: XCTestCase {
    func testDigestAndLittleEndianHeader() throws {
        let data = Data("hello".utf8)
        XCTAssertEqual(BoardTransfer.hash(data), 0x4f9f2cab)
        XCTAssertEqual(try BoardTransfer.begin(data: data, slot: 2), Data([1, 2, 5, 0, 0xab, 0x2c, 0x9f, 0x4f]))
        XCTAssertThrowsError(try BoardTransfer.begin(data: Data(repeating: 0, count: 8193), slot: 0))
        XCTAssertThrowsError(try BoardTransfer.begin(data: data, slot: 3))
    }
    func testSmallMTUReconstructsWholeJSON() throws {
        let data = Data((0..<8192).map { UInt8(truncatingIfNeeded: $0) })
        var reconstructed = Data()
        while reconstructed.count < data.count {
            let packet = try BoardTransfer.chunk(data: data, offset: reconstructed.count, maximumWriteLength: 20)
            XCTAssertLessThanOrEqual(packet.count, 20)
            XCTAssertEqual(Int(packet[1]) + Int(packet[2]) * 256, reconstructed.count)
            reconstructed.append(packet.dropFirst(3))
        }
        XCTAssertEqual(reconstructed, data)
        XCTAssertThrowsError(try BoardTransfer.chunk(data: data, offset: 8192, maximumWriteLength: 20))
        XCTAssertThrowsError(try BoardTransfer.chunk(data: data, offset: 0, maximumWriteLength: 3))
    }
    func testReceiptRequiresVersionAndExactSize() throws {
        let receipt = try BoardTransfer.Receipt(Data([1, 3, 2, 0, 5, 0, 5, 0, 0xab, 0x2c, 0x9f, 0x4f, 7, 0, 0, 0]))
        XCTAssertEqual(receipt.state, 3); XCTAssertEqual(receipt.generation, 7)
        XCTAssertEqual(receipt.hash, 0x4f9f2cab)
        XCTAssertThrowsError(try BoardTransfer.Receipt(Data(repeating: 0, count: 16)))
        XCTAssertThrowsError(try BoardTransfer.Receipt(Data([1, 3])))
    }
}

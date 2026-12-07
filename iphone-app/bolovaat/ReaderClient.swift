import Foundation

/// What GET /status returns. Only the fields the app shows are decoded.
struct ReaderStatus: Decodable {
    struct Battery: Decodable {
        let known: Bool?
        let pct: Double?
        let charging: Bool?
    }

    let ok: Bool?
    let mode: String?
    let battery: Battery?
    /// True on firmware that draws accented letters. Absent on older firmware.
    let accents: Bool?
}

enum ReaderError: LocalizedError {
    case badHost
    case http(Int)

    var errorDescription: String? {
        switch self {
        case .badHost:
            return "That reader address doesn't look right."
        case .http(let code):
            return "The reader answered with an error (\(code))."
        }
    }
}

/// Talks to the X4 Pro Terminal firmware over Wi-Fi, the same way its control
/// page does. Routes (native-firmware/x4pro-terminal/firmware/src/main.cpp):
///
///     GET  /status   JSON: mode, battery, whether accents are drawn, ...
///     GET  /text     the saved note, plain text
///     POST /text     replace the note (the reader saves it about 3 s after the last change)
///
/// The firmware can also show text once without saving it (POST /text?save=0,
/// with &captions=1 for its live captions view) and take text over Bluetooth.
/// This app writes real notes, so v1 uses plain POST /text over Wi-Fi.
final class ReaderClient {
    /// MAX_SAVED_BYTES in the firmware. It stores one byte per character.
    static let maxNoteCharacters = 3800

    let host: String
    private let session: URLSession

    init(host: String) {
        self.host = host
        let config = URLSessionConfiguration.ephemeral
        config.timeoutIntervalForRequest = 4
        config.timeoutIntervalForResource = 8
        config.waitsForConnectivity = false
        // The reader's web server handles one request at a time.
        config.httpMaximumConnectionsPerHost = 1
        session = URLSession(configuration: config)
    }

    /// "http://X4Pro.local/" -> "x4pro.local"
    static func normalize(_ raw: String) -> String {
        var host = raw.trimmingCharacters(in: .whitespacesAndNewlines).lowercased()
        for prefix in ["http://", "https://"] {
            if host.hasPrefix(prefix) {
                host.removeFirst(prefix.count)
            }
        }
        while host.hasSuffix("/") {
            host.removeLast()
        }
        return host
    }

    func status() async throws -> ReaderStatus {
        let (data, response) = try await session.data(from: try url("/status"))
        try Self.check(response)
        return try JSONDecoder().decode(ReaderStatus.self, from: data)
    }

    func note() async throws -> String {
        let (data, response) = try await session.data(from: try url("/text"))
        try Self.check(response)
        return String(decoding: data, as: UTF8.self)
    }

    /// `accents`: whether this reader draws accented letters (from `status()`).
    func setNote(_ text: String, accents: Bool) async throws {
        var request = URLRequest(url: try url("/text"))
        request.httpMethod = "POST"
        request.setValue("text/plain", forHTTPHeaderField: "Content-Type")
        let shaped = ReaderText.forReader(text, accents: accents)
        request.httpBody = Data(ReaderText.tail(shaped, maxCount: Self.maxNoteCharacters).utf8)
        let (_, response) = try await session.data(for: request)
        try Self.check(response)
    }

    private func url(_ path: String) throws -> URL {
        guard !host.isEmpty, let url = URL(string: "http://\(host)\(path)") else {
            throw ReaderError.badHost
        }
        return url
    }

    private static func check(_ response: URLResponse) throws {
        guard let http = response as? HTTPURLResponse else { return }
        guard (200..<300).contains(http.statusCode) else {
            throw ReaderError.http(http.statusCode)
        }
    }
}

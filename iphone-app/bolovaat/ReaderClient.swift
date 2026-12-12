import Foundation

/// What GET /status returns. Only the fields the app shows are decoded.
struct ReaderStatus: Decodable {
    struct Battery: Decodable {
        let known: Bool?
        let pct: Double?
        let charging: Bool?
    }

    let ok: Bool?
    /// "xteink_x4_pro" on X4 Pro Terminal firmware. This is how a search tells
    /// a reader from a printer or a router.
    let device: String?
    let mode: String?
    let battery: Battery?
    /// True on firmware that draws accented letters. Absent on older firmware.
    let accents: Bool?
    /// The reader's number address, like "192.168.1.20".
    let ip: String?
    /// How strongly the reader hears the Wi-Fi, in dBm. Closer to zero is stronger.
    let rssi: Double?

    struct Page: Decodable {
        /// The reader's own saved note on its page; 0 when the page isn't one.
        let id: Int?
        /// Changes whenever the reader swaps its page for another note.
        let rev: Int?
    }
    /// What is on the reader's page. Absent on firmware that keeps a single note.
    let note: Page?

    struct Countdown: Decodable {
        let active: Bool?
        let running: Bool?
        let finished: Bool?
        let remainingMs: Double?
        let totalMs: Double?
    }
    /// The reader's timer.
    let timer: Countdown?

    struct Sketch: Decodable {
        /// Changes whenever the drawing changes.
        let rev: Int?
        /// True on firmware that takes strokes drawn on the phone.
        let strokes: Bool?
    }
    /// The reader's drawing. Absent on firmware without Draw.
    let sketch: Sketch?
    /// Changes whenever the reader's task list changes, from anywhere.
    let todosRev: Int?
}

/// One task, in the shape the reader's /todos uses: {"t": "Buy milk", "d": false}.
struct ReaderTask: Codable, Identifiable, Equatable {
    var id = UUID()     // for this app's lists only; the reader has no ids
    var t: String
    var d: Bool

    private enum CodingKeys: String, CodingKey {
        case t, d
    }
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
///     GET  /status   JSON: mode, battery, address, whether accents are drawn, ...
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

    // MARK: Timer and drawing

    private func post(_ path: String, json: [String: Any]) async throws -> Data {
        var request = URLRequest(url: try url(path))
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        request.httpBody = try JSONSerialization.data(withJSONObject: json)
        let (data, response) = try await session.data(for: request)
        try Self.check(response)
        return data
    }

    /// POST /timer: "start" (with seconds), "pause", "resume", "add" (with
    /// seconds) or "cancel". The reader answers with its status.
    func timer(_ action: String, seconds: Int? = nil) async throws -> ReaderStatus {
        var body: [String: Any] = ["action": action]
        if let seconds {
            body["seconds"] = seconds
        }
        let data = try await post("/timer", json: body)
        return try JSONDecoder().decode(ReaderStatus.self, from: data)
    }

    /// POST /sketch: "clear", "undo" or "open" (shows Draw on the reader).
    func sketch(_ command: String) async throws {
        _ = try await post("/sketch", json: [command: true])
    }

    /// POST /sketch/stroke: a stroke drawn on the phone, as x0, y0, x1, y1...
    /// in the reader's screen pixels. `join` carries on the stroke before it,
    /// so a long stroke sent in pieces is one Undo on the reader.
    func stroke(_ points: [Int], join: Bool) async throws {
        _ = try await post("/sketch/stroke", json: ["points": points, "join": join])
    }

    /// GET /sketch.bmp: the reader's drawing, black on white, 800 by 480.
    func sketchImage() async throws -> Data {
        let (data, response) = try await session.data(from: try url("/sketch.bmp"))
        try Self.check(response)
        return data
    }

    // MARK: Tasks

    /// The reader keeps up to this many tasks.
    static let maxTasks = 40

    func tasks() async throws -> [ReaderTask] {
        let (data, response) = try await session.data(from: try url("/todos"))
        try Self.check(response)
        return try JSONDecoder().decode([ReaderTask].self, from: data)
    }

    /// Replaces the reader's task list and shows it on the reader.
    func setTasks(_ tasks: [ReaderTask], accents: Bool) async throws {
        var request = URLRequest(url: try url("/todos"))
        request.httpMethod = "POST"
        request.setValue("application/json", forHTTPHeaderField: "Content-Type")
        let shaped = tasks.prefix(Self.maxTasks).map {
            ReaderTask(t: ReaderText.forReader($0.t, accents: accents), d: $0.d)
        }
        request.httpBody = try JSONEncoder().encode(Array(shaped))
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

/// Finds a reader on the Wi-Fi this iPhone is on.
///
/// Every reader answers to the name x4pro.local, but some routers don't pass
/// that kind of name along. So the search can also ask each address on the
/// network in turn, and keep the one that answers GET /status as a reader.
enum ReaderFinder {
    /// The name every reader answers to (HOSTNAME in the firmware).
    static let defaultHost = "x4pro.local"
    /// What the firmware calls itself in GET /status.
    static let deviceName = "xteink_x4_pro"
    /// How many addresses are asked at once.
    private static let parallel = 40

    private static let session: URLSession = {
        let config = URLSessionConfiguration.ephemeral
        config.waitsForConnectivity = false
        config.timeoutIntervalForResource = 6
        config.requestCachePolicy = .reloadIgnoringLocalCacheData
        return URLSession(configuration: config)
    }()

    /// Asks one address whether it is a reader. nil when it isn't one, or when
    /// it doesn't answer in time.
    static func probe(_ host: String, timeout: TimeInterval) async -> ReaderStatus? {
        guard let url = URL(string: "http://\(host)/status") else { return nil }
        var request = URLRequest(url: url)
        request.timeoutInterval = timeout
        do {
            let (data, response) = try await session.data(for: request)
            guard let http = response as? HTTPURLResponse, http.statusCode == 200 else { return nil }
            let status = try JSONDecoder().decode(ReaderStatus.self, from: data)
            return status.device == deviceName ? status : nil
        } catch {
            return nil
        }
    }

    /// This iPhone's own address on Wi-Fi, as a number. nil when Wi-Fi is off
    /// or not joined to a network.
    static func wifiAddress() -> UInt32? {
        var list: UnsafeMutablePointer<ifaddrs>?
        guard getifaddrs(&list) == 0 else { return nil }
        defer { freeifaddrs(list) }
        var cursor = list
        while let item = cursor {
            let entry = item.pointee
            cursor = entry.ifa_next
            // en0 is Wi-Fi on an iPhone.
            guard String(cString: entry.ifa_name) == "en0",
                  (Int32(entry.ifa_flags) & IFF_UP) != 0,
                  let address = entry.ifa_addr,
                  address.pointee.sa_family == sa_family_t(AF_INET) else { continue }
            let raw = address.withMemoryRebound(to: sockaddr_in.self, capacity: 1) {
                $0.pointee.sin_addr.s_addr
            }
            return UInt32(bigEndian: raw)
        }
        return nil
    }

    /// The other addresses on this iPhone's network: the 253 that share the
    /// first three numbers of the phone's own address, which is the whole
    /// network on a home router.
    static func neighbours() -> [String] {
        guard let own = wifiAddress() else { return [] }
        let base = own & 0xFFFF_FF00
        var hosts: [String] = []
        for last in UInt32(1)...UInt32(254) where (base | last) != own {
            hosts.append(dotted(base | last))
        }
        return hosts
    }

    static func dotted(_ value: UInt32) -> String {
        "\((value >> 24) & 0xFF).\((value >> 16) & 0xFF).\((value >> 8) & 0xFF).\(value & 0xFF)"
    }

    /// Asks every address on the network, a few dozen at a time. Returns the
    /// address of the first reader that answers, or nil when none does.
    /// `progress` gets how far through the network the search is, 0 to 1.
    static func scan(progress: @escaping @MainActor @Sendable (Double) -> Void) async -> String? {
        let hosts = neighbours()
        guard !hosts.isEmpty else { return nil }
        let total = Double(hosts.count)
        return await withTaskGroup(of: (String, Bool).self, returning: String?.self) { group in
            var waiting = hosts.makeIterator()
            var started = 0
            while started < parallel, let host = waiting.next() {
                group.addTask {
                    let status = await ReaderFinder.probe(host, timeout: 1.5)
                    return (host, status != nil)
                }
                started += 1
            }
            var done = 0.0
            while let (host, isReader) = await group.next() {
                if isReader {
                    group.cancelAll()
                    return host
                }
                done += 1
                await progress(done / total)
                if Task.isCancelled {
                    group.cancelAll()
                    return nil
                }
                if let another = waiting.next() {
                    group.addTask {
                        let status = await ReaderFinder.probe(another, timeout: 1.5)
                        return (another, status != nil)
                    }
                }
            }
            return nil
        }
    }
}

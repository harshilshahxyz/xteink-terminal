import Foundation
import SwiftUI

/// Decides when a half-finished phrase is worth a screen update on the reader:
/// at least `minWords` new words and `minGap` seconds since the last update.
/// E-ink is slow to redraw, so sending every changed word would only flicker.
/// Finished phrases always go out.
struct SendPolicy {
    var minWords = 4
    var minGap: TimeInterval = 1.0

    private var lastSend = Date.distantPast
    private var sentWords = 0
    private var sentText = ""

    init() {}

    mutating func shouldSendPartial(_ text: String, now: Date = Date()) -> Bool {
        guard text != sentText else { return false }
        let words = text.split(whereSeparator: { $0.isWhitespace }).count
        guard words - sentWords >= minWords, now.timeIntervalSince(lastSend) >= minGap else {
            return false
        }
        lastSend = now
        sentText = text
        sentWords = words
        return true
    }

    mutating func sentFinal(now: Date = Date()) {
        lastSend = now
        sentText = ""
        sentWords = 0
    }
}

/// The one note this app edits, and its link to the reader.
///
/// The note lives on the phone (saved between launches) and is mirrored to the
/// reader's Notes screen. Every change, typed or spoken, sends the whole note
/// again, exactly as the reader's control page does.
@MainActor
final class NoteModel: ObservableObject {
    enum Link: Equatable {
        case checking
        case connected(battery: Int?)
        case offline(reason: String)
    }

    /// Settled text: typed, or finished phrases from dictation.
    @Published var note: String = "" {
        didSet { noteChanged(from: oldValue) }
    }
    /// The phrase dictation is still working out. Not part of `note` yet.
    @Published var partial: String = ""
    @Published var host: String = "x4pro.local"
    @Published var link: Link = .checking
    @Published var micState: Dictation.State = .idle
    @Published var problem: String?
    /// True once this phone has reached a reader at least once. Until then the
    /// app is a plain dictation notepad, and "no reader" is not shown as a fault.
    @Published private(set) var hasSeenReader = false

    private enum Keys {
        static let host = "readerHost"
        static let note = "note"
        static let seenReader = "seenReader"
    }

    private let defaults = UserDefaults.standard
    private let dictation = Dictation()
    private var client = ReaderClient(host: "x4pro.local")
    private var policy = SendPolicy()

    private var loading = false     // true while the note is being set from storage or from the reader
    private var pending: String?    // newest text waiting to go out
    private var sending = false     // a request is in flight
    private var unsent = false      // the reader doesn't have the latest text yet
    private var readerDrawsAccents = false  // from GET /status; false on older firmware

    init() {
        if let saved = defaults.string(forKey: Keys.host), !saved.isEmpty {
            host = saved
            client = ReaderClient(host: saved)
        }
        hasSeenReader = defaults.bool(forKey: Keys.seenReader)
        loading = true
        note = defaults.string(forKey: Keys.note) ?? ""
        loading = false

        dictation.onPartial = { [weak self] text in self?.gotPartial(text) }
        dictation.onFinal = { [weak self] text in self?.gotFinal(text) }
        dictation.onState = { [weak self] state in self?.micState = state }
        dictation.onProblem = { [weak self] message in self?.problem = message }
    }

    // MARK: Reader link

    var isConnected: Bool {
        if case .connected = link { return true }
        return false
    }

    /// The reader's state spelled out, for Settings.
    var linkDetail: String {
        switch link {
        case .checking:
            return "Looking for the reader at \(host)"
        case .offline(let reason):
            return "Can't reach the reader at \(host): \(reason)"
        case .connected(let battery):
            if let battery {
                return "Connected, battery \(battery)%"
            }
            return "Connected"
        }
    }

    /// Keeps checking on the reader for as long as the main screen is up.
    func run() async {
        while !Task.isCancelled {
            await refresh()
            let seconds: UInt64 = isConnected ? 10 : 3
            try? await Task.sleep(nanoseconds: seconds * 1_000_000_000)
        }
    }

    func refresh() async {
        let wasConnected = isConnected
        do {
            let status = try await client.status()
            var battery: Int?
            if let b = status.battery, b.known == true, let pct = b.pct {
                battery = Int(pct.rounded())
            }
            link = .connected(battery: battery)
            readerDrawsAccents = status.accents == true
            if !hasSeenReader {
                hasSeenReader = true
                defaults.set(true, forKey: Keys.seenReader)
            }
            if !wasConnected {
                if unsent {
                    push()                      // the reader missed something while it was away
                } else if note.isEmpty {
                    await loadFromReader()      // start from what the reader already has
                }
            }
        } catch {
            link = .offline(reason: Self.reason(for: error))
        }
    }

    /// A short, plain reason the reader could not be reached.
    static func reason(for error: Error) -> String {
        if let readerError = error as? ReaderError {
            return readerError.errorDescription ?? "it gave an unexpected answer"
        }
        guard let urlError = error as? URLError else {
            return error.localizedDescription
        }
        switch urlError.code {
        case .cannotFindHost, .dnsLookupFailed:
            return "nothing on this Wi-Fi answers to that name"
        case .timedOut:
            return "no answer"
        case .cannotConnectToHost:
            return "found it, but it refused the connection"
        case .networkConnectionLost:
            return "the connection dropped"
        case .notConnectedToInternet:
            return "no network, or Local Network access is off for this app"
        case .appTransportSecurityRequiresSecureConnection:
            return "iOS blocked the plain HTTP connection"
        default:
            return urlError.localizedDescription
        }
    }

    func setHost(_ raw: String) {
        let cleaned = ReaderClient.normalize(raw)
        guard !cleaned.isEmpty, cleaned != host else { return }
        host = cleaned
        defaults.set(cleaned, forKey: Keys.host)
        client = ReaderClient(host: cleaned)
        link = .checking
        Task { await refresh() }
    }

    /// Replaces the note on the phone with the one saved on the reader.
    func loadFromReader() async {
        do {
            let text = try await client.note()
            loading = true
            note = text
            loading = false
            unsent = false
        } catch {
            problem = "Couldn't load the note from the reader."
        }
    }

    /// Clears the note here and on the reader.
    func clear() {
        partial = ""
        if note.isEmpty {
            push()
        } else {
            note = ""
        }
    }

    // MARK: Microphone

    func toggleMic() {
        switch micState {
        case .idle:
            problem = nil
            policy = SendPolicy()
            Task { await dictation.start() }
        case .listening:
            Task { await dictation.stop() }
        case .preparing:
            dictation.cancelStart()
        case .stopping:
            break
        }
    }

    /// Called when the app leaves the foreground. v1 doesn't listen in the background.
    func pause() {
        if micState == .listening {
            Task { await dictation.stop() }
        }
    }

    private func gotPartial(_ text: String) {
        partial = text
        if policy.shouldSendPartial(text) {
            push()
        }
    }

    private func gotFinal(_ text: String) {
        partial = ""
        policy.sentFinal()
        let phrase = text.trimmingCharacters(in: .whitespacesAndNewlines)
        if phrase.isEmpty {
            push()      // takes a stale half-phrase off the reader's screen
        } else {
            note = Self.join(note, phrase)      // didSet sends it
        }
    }

    // MARK: Sending

    private func noteChanged(from old: String) {
        guard note != old else { return }
        defaults.set(note, forKey: Keys.note)
        if !loading {
            push()
        }
    }

    /// What the reader should show: the note, plus the phrase still in progress.
    private var textForReader: String {
        let phrase = partial.trimmingCharacters(in: .whitespacesAndNewlines)
        return phrase.isEmpty ? note : Self.join(note, phrase)
    }

    static func join(_ head: String, _ phrase: String) -> String {
        guard let last = head.last else { return phrase }
        return last.isWhitespace ? head + phrase : head + " " + phrase
    }

    /// Newest text wins: one request at a time, and anything that changes while
    /// a request is in flight replaces whatever was waiting.
    private func push() {
        pending = textForReader
        unsent = true
        if !sending {
            pump()
        }
    }

    private func pump() {
        guard let text = pending else { return }
        pending = nil
        sending = true
        let client = self.client
        let accents = readerDrawsAccents
        Task { [weak self] in
            var failure: Error?
            do {
                try await client.setNote(text, accents: accents)
            } catch {
                failure = error
            }
            guard let self else { return }
            self.sending = false
            if failure == nil {
                if self.pending == nil {
                    self.unsent = false
                } else {
                    self.pump()
                }
            } else {
                // Leave `unsent` set; refresh() sends the latest text when the reader is back.
                self.pending = nil
                if let failure {
                    self.link = .offline(reason: Self.reason(for: failure))
                }
            }
        }
    }
}

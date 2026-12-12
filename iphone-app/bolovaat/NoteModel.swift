import Foundation
import FoundationModels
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

/// A fix for something dictation keeps getting wrong, usually a name: when it
/// writes `heard`, the note gets `meant` instead.
struct Correction: Codable, Identifiable, Equatable {
    var id = UUID()
    var heard: String
    var meant: String
}

enum Corrections {
    /// Applies each fix to whole words only, whatever the capital letters, so
    /// "shaw" changes "Shaw" and "shaw." but never "Shawn".
    static func apply(_ list: [Correction], to text: String) -> String {
        var result = text
        for item in list {
            let words = item.heard.split(whereSeparator: { $0.isWhitespace })
            guard !words.isEmpty else { continue }
            let body = words
                .map { NSRegularExpression.escapedPattern(for: String($0)) }
                .joined(separator: "\\s+")
            let pattern = "(?<![\\p{L}\\p{N}])" + body + "(?![\\p{L}\\p{N}])"
            guard let regex = try? NSRegularExpression(pattern: pattern, options: [.caseInsensitive]) else {
                continue
            }
            let range = NSRange(result.startIndex..., in: result)
            result = regex.stringByReplacingMatches(in: result, options: [], range: range,
                                                    withTemplate: NSRegularExpression.escapedTemplate(for: item.meant))
        }
        return result
    }
}

/// The last few seconds of microphone loudness, for the waveform. It is its
/// own object so that only the waveform redraws when a new value arrives.
@MainActor
final class LevelMeter: ObservableObject {
    static let count = 56

    @Published private(set) var levels: [Float] = Array(repeating: 0, count: LevelMeter.count)

    func add(_ values: [Float]) {
        var next = levels
        next.append(contentsOf: values)
        if next.count > Self.count {
            next.removeFirst(next.count - Self.count)
        }
        levels = next
    }

    func reset() {
        levels = Array(repeating: 0, count: Self.count)
    }
}

/// One note in the phone's own list.
struct Note: Codable, Identifiable, Equatable {
    var id = UUID()
    var text: String
    /// The folder it is filed in; nil for none.
    var folder: String?
    /// A short title, written by the phone or typed. nil until there is one.
    var heading: String?
    /// The text as it was before the last tidy-up.
    var original: String?
    var created = Date()
    var modified = Date()

    /// The note's title if it has one, and otherwise its first line with
    /// anything on it.
    var title: String {
        if let heading, !heading.isEmpty { return heading }
        for line in text.split(whereSeparator: \.isNewline) {
            let trimmed = line.trimmingCharacters(in: .whitespaces)
            if !trimmed.isEmpty { return trimmed }
        }
        return ""
    }

    /// What follows the title, as one line.
    var preview: String {
        let lines = text.split(whereSeparator: \.isNewline)
            .map { $0.trimmingCharacters(in: .whitespaces) }
            .filter { !$0.isEmpty }
        if let heading, !heading.isEmpty { return lines.joined(separator: " ") }
        return lines.dropFirst().joined(separator: " ")
    }
}

/// Keeps the notes in one file in the app's own folder on the iPhone.
enum NoteStore {
    private static var folder: URL {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)[0]
    }

    private static var file: URL { folder.appendingPathComponent("notes.json") }

    /// nil when nothing has been saved yet.
    static func load() -> [Note]? {
        guard let data = try? Data(contentsOf: file) else { return nil }
        if let notes = try? JSONDecoder().decode([Note].self, from: data) {
            return notes
        }
        // A file that can't be read is set aside, never written over.
        let aside = folder.appendingPathComponent("notes-unreadable.json")
        try? FileManager.default.removeItem(at: aside)
        try? FileManager.default.moveItem(at: file, to: aside)
        return nil
    }

    static func save(_ notes: [Note]) {
        guard let data = try? JSONEncoder().encode(notes) else { return }
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        try? data.write(to: file, options: .atomic)
    }
}

/// A note as a file to send somewhere else: Markdown or plain text.
enum NoteFile {
    /// A file name made from the note's first words.
    static func name(for text: String, ext: String) -> String {
        let title = Note(text: text).title
        let kept = title.unicodeScalars.map { scalar -> Character in
            CharacterSet.alphanumerics.contains(scalar) || scalar == "-" || scalar == "_"
                ? Character(scalar) : " "
        }
        let words = String(kept).split(separator: " ").prefix(6).joined(separator: " ")
        let stem = String(words.prefix(48)).trimmingCharacters(in: .whitespaces)
        return (stem.isEmpty ? "Note" : stem) + "." + ext
    }

    /// Writes every note as a Markdown file into one temporary folder. Notes
    /// with the same first words get a number after the name.
    static func writeAll(_ notes: [Note]) -> [URL] {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("SendAll", isDirectory: true)
        try? FileManager.default.removeItem(at: folder)
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        var used = Set<String>()
        var urls: [URL] = []
        for note in notes {
            let base = name(for: note.title, ext: "md")
            var file = base
            var number = 2
            while used.contains(file.lowercased()) {
                file = String(base.dropLast(3)) + " \(number).md"
                number += 1
            }
            used.insert(file.lowercased())
            let url = folder.appendingPathComponent(file)
            let body = note.text.hasSuffix("\n") ? note.text : note.text + "\n"
            if (try? body.write(to: url, atomically: true, encoding: .utf8)) != nil {
                urls.append(url)
            }
        }
        return urls
    }

    /// Writes the note into the temporary folder and says where it is.
    static func write(_ text: String, ext: String) -> URL? {
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent("Send", isDirectory: true)
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let url = folder.appendingPathComponent(name(for: text, ext: ext))
        let body = text.hasSuffix("\n") ? text : text + "\n"
        do {
            try body.write(to: url, atomically: true, encoding: .utf8)
            return url
        } catch {
            return nil
        }
    }
}

/// A title the phone's language model writes for a note.
@Generable
struct WrittenTitle {
    @Guide(description: "A title of two to six words for the note, with no quotation marks and no full stop")
    var title: String
}

/// The to-dos the phone's language model finds in a note.
@Generable
struct WrittenTasks {
    @Guide(description: "Each thing the note says to do, as a short instruction that starts with a verb. Empty when the note has nothing to do.")
    var tasks: [String]
}

/// Writing help from the language model built into the iPhone. The note never
/// leaves the phone. Only iPhones that run Apple Intelligence have the model,
/// so everything here is offered only when `isAvailable` says so.
enum Scribe {
    /// The ways a note can be tidied.
    enum Style: String, CaseIterable, Identifiable {
        case structured = "Structured note"
        case clean = "Clean up"
        case list = "Bullet points"
        case summary = "Summary"

        var id: String { rawValue }

        var symbol: String {
            switch self {
            case .structured: return "text.justify.left"
            case .clean: return "wand.and.stars"
            case .list: return "list.bullet"
            case .summary: return "text.quote"
            }
        }

        var instructions: String {
            let rules = " Keep every fact, name, number and date. Do not add anything that is not in the note. Reply with the note only, with nothing before or after it."
            switch self {
            case .structured:
                return "You tidy dictated notes. Rewrite the note you are given as a clear, organised note in Markdown: a short heading that starts with ## for each topic, and bullet points that start with a dash where they help." + rules
            case .clean:
                return "You tidy dictated notes. Rewrite the note you are given in clear sentences and short paragraphs. Fix grammar and punctuation, and take out filler words and repeats, but keep the speaker's own words and meaning." + rules
            case .list:
                return "You tidy dictated notes. Rewrite the note you are given as a list of short bullet points, each on its own line and starting with a dash." + rules
            case .summary:
                return "You tidy dictated notes. Summarise the note you are given in two or three plain sentences." + rules
            }
        }
    }

    enum Problem: Error {
        case tooLong
    }

    /// The model works on one screenful or so at a time.
    static let longest = 6000

    static var isAvailable: Bool {
        if case .available = SystemLanguageModel.default.availability {
            return true
        }
        return false
    }

    static func tidy(_ text: String, style: Style) async throws -> String {
        guard text.count <= longest else { throw Problem.tooLong }
        let session = LanguageModelSession(instructions: style.instructions)
        let response = try await session.respond(to: text)
        return response.content.trimmingCharacters(in: .whitespacesAndNewlines)
    }

    static func title(for text: String) async throws -> String {
        let session = LanguageModelSession(instructions: "You name notes. Give the note you are shown a short, plain title that says what it is about.")
        let response = try await session.respond(to: String(text.prefix(1500)), generating: WrittenTitle.self)
        return response.content.title
            .trimmingCharacters(in: CharacterSet.whitespacesAndNewlines.union(CharacterSet(charactersIn: "\"'.")))
    }

    static func tasks(in text: String) async throws -> [String] {
        guard text.count <= longest else { throw Problem.tooLong }
        let session = LanguageModelSession(instructions: "You find to-dos in notes. List only the things the note says to do. Do not invent any.")
        let response = try await session.respond(to: text, generating: WrittenTasks.self)
        return response.content.tasks
    }

    /// What to tell the person when the model could not do it.
    static func message(for error: Error?) -> String {
        if error is Problem {
            return "This note is too long for the iPhone to tidy in one go. Try it on a shorter note."
        }
        return "The iPhone couldn't do that just now. Try again in a moment."
    }
}

/// The notes on this iPhone, the one on the page, and its link to the reader.
///
/// Notes live on the phone (saved between launches). The one on the page is
/// mirrored to the reader's Notes screen: every change, typed or spoken, sends
/// the whole note again, exactly as the reader's control page does. Opening
/// another note sends that one.
@MainActor
final class NoteModel: ObservableObject {
    enum Link: Equatable {
        case checking
        case connected(battery: Int?)
        case offline(reason: String)
    }

    /// A search of this Wi-Fi for a reader.
    enum Search: Equatable {
        case idle
        case running(Double)    // how far through the network, 0 to 1
        case found(String)
        case notFound
        case noWiFi
    }

    /// The note on the page. Settled text: typed, or finished phrases from dictation.
    @Published var note: String = "" {
        didSet { noteChanged(from: oldValue) }
    }
    /// Every note on this iPhone, in no particular order. `note` is the text
    /// of the one whose id is `currentID`.
    @Published private(set) var notes: [Note] = []
    @Published private(set) var currentID = UUID()
    /// True on an iPhone that has the built-in language model, so the note
    /// can be tidied, titled and searched for to-dos without leaving the phone.
    @Published private(set) var hasScribe = false
    /// True while the phone is rewriting the note or looking for to-dos.
    @Published private(set) var scribeBusy = false
    /// To-dos found in the note, waiting for a yes before they join the tasks.
    @Published var foundTasks: [String]?
    /// The phrase dictation is still working out. Not part of `note` yet.
    @Published var partial: String = ""
    @Published var host: String = "x4pro.local"
    @Published var link: Link = .checking
    @Published var micState: Dictation.State = .idle
    @Published var problem: String?
    /// True once this phone has reached a reader at least once. Until then the
    /// app is a plain dictation notepad, and "no reader" is not shown as a fault.
    @Published private(set) var hasSeenReader = false
    /// Why the last try at the reader failed, for the setup screen's advice.
    @Published private(set) var linkFailure: URLError.Code?
    /// The number address and Wi-Fi signal (dBm) the reader last reported.
    @Published private(set) var readerAddress: String?
    @Published private(set) var readerSignal: Int?
    @Published private(set) var search: Search = .idle
    /// How far the first-run speech model download has got (0 to 1); nil when
    /// none is running.
    @Published private(set) var modelDownload: Double?
    /// When the mic started listening, for the timer.
    @Published private(set) var listeningSince: Date?
    /// Fixes for names and words dictation gets wrong.
    @Published var corrections: [Correction] = [] {
        didSet { saveCorrections() }
    }
    /// True while the last dictated phrase can still be taken back.
    @Published private(set) var canUndo = false

    /// The task list, shared with the reader's Tasks screen.
    @Published var tasks: [ReaderTask] = [] {
        didSet { tasksChanged(from: oldValue) }
    }

    /// When the task list here last matched the reader's, for the line under
    /// the list on the Tasks screen.
    @Published private(set) var tasksSyncedAt: Date?

    @Published private(set) var tasksUnsent = false {
        didSet { defaults.set(tasksUnsent, forKey: Keys.tasksPending) }
    }
    @Published private(set) var taskSyncFailed = false

    /// Microphone loudness for the waveform.
    let meter = LevelMeter()

    private enum Keys {
        static let host = "readerHost"
        static let note = "note"            // the single note of versions before 1.2
        static let currentNote = "currentNote"
        static let seenReader = "seenReader"
        static let corrections = "corrections"
        static let tasks = "tasks"
        static let tasksPending = "tasksPending"
        static let notePending = "notePending"
    }

    private let defaults = UserDefaults.standard
    private let dictation = Dictation()
    private var client = ReaderClient(host: "x4pro.local")
    private var policy = SendPolicy()

    private var loading = false     // true while the note is being set from storage or from the reader
    private var pending: String?    // newest text waiting to go out
    private var sending = false     // a request is in flight
    private var unsent = false {
        didSet { defaults.set(unsent, forKey: Keys.notePending) }
    }
    private var noteVersion = 0
    private var readerDrawsAccents = false  // from GET /status; false on older firmware
    private var searchTask: Task<Void, Never>?
    private var readerNoteRev: Int?     // the reader's note.rev, as last seen
    private var saveTask: Task<Void, Never>?    // a write of the notes file, a moment from now
    private var titling = false         // the phone is writing a title for a note
    private var freshPage = false       // the next send puts a different note on the reader's page
    private var freshPageStamp = 0      // goes up each time that is asked for
    private var readerTodosRev: Int?        // the reader's todosRev, as last seen
    private var loadingTasks = false        // true while tasks are being set from storage or the reader
    private var pushingTasks = false
    private var taskVersion = 0
    private var tasksPush: Task<Void, Never>?
    /// The note before and after the last dictated phrase. Undo puts `before`
    /// back, but only while the note is still exactly `after`.
    private var lastPhrase: (before: String, after: String)?

    init() {
        if let saved = defaults.string(forKey: Keys.host), !saved.isEmpty {
            host = saved
            client = ReaderClient(host: saved)
        }
        hasSeenReader = defaults.bool(forKey: Keys.seenReader)
        var stored = NoteStore.load() ?? []
        if stored.isEmpty {
            // The first run with a list of notes: the one note this app used
            // to keep becomes the first of them.
            stored = [Note(text: defaults.string(forKey: Keys.note) ?? "")]
            NoteStore.save(stored)
        }
        let last = defaults.string(forKey: Keys.currentNote).flatMap { UUID(uuidString: $0) }
        let open = stored.first { $0.id == last }
            ?? stored.max { $0.modified < $1.modified }
            ?? stored[0]
        notes = stored
        currentID = open.id
        hasScribe = Scribe.isAvailable
        loading = true
        note = open.text
        loading = false
        if let data = defaults.data(forKey: Keys.corrections),
           let saved = try? JSONDecoder().decode([Correction].self, from: data) {
            corrections = saved
        }
        if let data = defaults.data(forKey: Keys.tasks),
           let saved = try? JSONDecoder().decode([ReaderTask].self, from: data) {
            loadingTasks = true
            tasks = saved
            loadingTasks = false
            tasksUnsent = defaults.bool(forKey: Keys.tasksPending)
        }
        unsent = defaults.bool(forKey: Keys.notePending)

        dictation.onPartial = { [weak self] text in self?.gotPartial(text) }
        dictation.onFinal = { [weak self] text in self?.gotFinal(text) }
        dictation.onState = { [weak self] state in self?.micChanged(to: state) }
        dictation.onProblem = { [weak self] message in self?.problem = message }
        dictation.onDownload = { [weak self] fraction in self?.modelDownload = fraction }
        dictation.onLevels = { [weak self] values in self?.meter.add(values) }
    }

    // MARK: Reader link

    var isConnected: Bool {
        if case .connected = link { return true }
        return false
    }

    var isSearching: Bool {
        if case .running = search { return true }
        return false
    }

    /// The reader's state in a line, for Settings.
    var linkDetail: String {
        switch link {
        case .checking:
            return "Looking for the reader at \(host)"
        case .offline(let reason):
            if !hasSeenReader {
                return "Not set up. bolovaat works without one."
            }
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
        var misses = 0
        while !Task.isCancelled {
            await refresh()
            misses = isConnected ? 0 : misses + 1
            // A reader found by its number address can be given a new number
            // by the router. Its name still works on most networks, so try
            // that now and then.
            if misses > 0, misses % 5 == 0, host != ReaderFinder.defaultHost, !isSearching {
                let byName = await ReaderFinder.probe(ReaderFinder.defaultHost, timeout: 2)
                if byName != nil {
                    setHost(ReaderFinder.defaultHost)
                }
            }
            let seconds: UInt64 = isConnected ? 4 : 3
            try? await Task.sleep(nanoseconds: seconds * 1_000_000_000)
        }
    }

    func refresh() async {
        let client = self.client
        let wasConnected = isConnected
        let previousVersion = noteVersion
        do {
            let status = try await client.status()
            guard self.client === client else { return }
            var battery: Int?
            if let b = status.battery, b.known == true, let pct = b.pct {
                battery = Int(pct.rounded())
            }
            link = .connected(battery: battery)
            linkFailure = nil
            readerAddress = status.ip
            readerSignal = status.rssi.map { Int($0.rounded()) }
            readerDrawsAccents = status.accents == true
            // The reader swapped its page for another note (its + button, or
            // one of its saved notes). Follow it, or the next words from this
            // phone would write the open note over the reader's.
            let rev = status.note?.rev
            let swapped = wasConnected && rev != nil && readerNoteRev != nil && rev != readerNoteRev
            readerNoteRev = rev
            if swapped && micState == .idle && !unsent && previousVersion == noteVersion {
                await followReader()
            }

            // The reader's timer, and its drawing while the Draw tab is showing.
            guard self.client === client else { return }
            takeTimer(status.timer)
            let takes = status.sketch?.strokes == true
            if takes != readerTakesStrokes { readerTakesStrokes = takes }
            sketchRev = status.sketch?.rev
            if watchingSketch && sketchRev != shownSketchRev {
                await loadSketch()
            }

            // Tasks: send what the reader doesn't have yet; otherwise take the
            // reader's list when it changed there (a task ticked on its screen).
            guard self.client === client else { return }
            if tasksUnsent {
                await pushTasks()
            } else if !wasConnected || taskSyncFailed || status.todosRev != readerTodosRev {
                await loadTasks(justConnected: !wasConnected)
            } else {
                markTasksSynced()
            }
            guard self.client === client else { return }
            if !taskSyncFailed { readerTodosRev = status.todosRev }
            if !hasSeenReader {
                hasSeenReader = true
                defaults.set(true, forKey: Keys.seenReader)
            }
            if !wasConnected {
                if unsent {
                    // The reader missed something while it was away, and may
                    // have put a saved note of its own on the page since.
                    wantFreshPage()
                    push()
                } else if note.isEmpty && previousVersion == noteVersion && micState == .idle {
                    // Start from what the reader has, if this phone doesn't have it yet.
                    await followReader(unknownOnly: true)
                }
            }
        } catch {
            guard self.client === client else { return }
            link = .offline(reason: Self.reason(for: error))
            linkFailure = (error as? URLError)?.code
        }
    }

    // MARK: Finding a reader

    /// Looks for a reader on this Wi-Fi: by its name first, then by asking
    /// each address on the network.
    func findReader() {
        guard !isSearching else { return }
        search = .running(0)
        searchTask = Task { [weak self] in
            let byName = await ReaderFinder.probe(ReaderFinder.defaultHost, timeout: 3)
            guard !Task.isCancelled else { return }
            if byName != nil {
                self?.adopt(ReaderFinder.defaultHost)
                return
            }
            guard ReaderFinder.wifiAddress() != nil else {
                self?.search = .noWiFi
                return
            }
            let found = await ReaderFinder.scan { [weak self] fraction in
                guard let self, self.isSearching else { return }
                self.search = .running(fraction)
            }
            guard !Task.isCancelled else { return }
            if let found {
                self?.adopt(found)
            } else {
                self?.search = .notFound
            }
        }
    }

    func stopSearch() {
        searchTask?.cancel()
        searchTask = nil
        if isSearching {
            search = .idle
        }
    }

    private func adopt(_ found: String) {
        search = .found(found)
        connect(to: found)
    }

    /// Uses an address the person typed.
    func useAddress(_ raw: String) {
        let cleaned = ReaderClient.normalize(raw)
        guard !cleaned.isEmpty else { return }
        stopSearch()
        search = .idle
        connect(to: cleaned)
    }

    private func connect(to address: String) {
        if address == host {
            link = .checking
            Task { await refresh() }
        } else {
            setHost(address)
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
        readerNoteRev = nil
        timerState = .none
        sketch = nil
        sketchRev = nil
        shownSketchRev = nil
        tasksSyncedAt = nil
        taskSyncFailed = false
        link = .checking
        Task { await refresh() }
    }

    /// Replaces the note on the page with what the reader is showing.
    func loadFromReader() async {
        let client = self.client
        let version = noteVersion
        do {
            let text = try await client.note()
            // Don't replace newer typing or dictation with a delayed response.
            guard client === self.client, version == noteVersion, micState == .idle else { return }
            loading = true
            note = text
            loading = false
            unsent = false
        } catch {
            guard client === self.client else { return }
            problem = "Couldn't load the note from the reader."
        }
    }

    /// Empties the note on the page, here and on the reader.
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
            meter.reset()
            Task { await dictation.start() }
        case .listening:
            Task { await dictation.stop() }
        case .preparing:
            dictation.cancelStart()
        case .stopping:
            break
        }
    }

    /// Called when the app leaves the foreground, and when the Notes screen is
    /// left. v1 doesn't listen in the background.
    func pause(cancelPreparation: Bool = false) {
        saveNow()
        titleIfNeeded(currentID)
        if cancelPreparation && micState == .preparing {
            dictation.cancelStart()
        } else if micState == .listening {
            Task { await dictation.stop() }
        }
    }

    private func micChanged(to state: Dictation.State) {
        micState = state
        if state == .listening {
            if listeningSince == nil {
                listeningSince = Date()
            }
        } else {
            listeningSince = nil
        }
        if state != .preparing {
            modelDownload = nil
        }
    }

    private func gotPartial(_ text: String) {
        let fixed = Corrections.apply(corrections, to: text)
        partial = fixed
        if policy.shouldSendPartial(fixed) {
            push()
        }
    }

    private func gotFinal(_ text: String) {
        partial = ""
        policy.sentFinal()
        let phrase = Corrections.apply(corrections, to: text)
            .trimmingCharacters(in: .whitespacesAndNewlines)
        if phrase.isEmpty {
            push()      // takes a stale half-phrase off the reader's screen
        } else {
            let before = note
            let after = Self.join(note, phrase)
            lastPhrase = (before, after)
            note = after        // didSet sends it
            canUndo = true
        }
    }

    /// Takes back the last dictated phrase.
    func undoLastPhrase() {
        guard let last = lastPhrase, note == last.after else { return }
        lastPhrase = nil
        note = last.before
    }

    // MARK: Notes on this iPhone

    /// Newest first.
    var notesByDate: [Note] {
        notes.sorted { $0.modified > $1.modified }
    }

    /// The folders in use, A to Z. A folder lasts as long as a note is in it.
    var folders: [String] {
        Set(notes.compactMap(\.folder)).sorted {
            $0.localizedCaseInsensitiveCompare($1) == .orderedAscending
        }
    }

    /// The folder of the note on the page.
    var currentFolder: String? {
        notes.first { $0.id == currentID }?.folder
    }

    /// The notes that hold every word of `query`, in `folder` if one is given.
    func notes(matching query: String, in folder: String?) -> [Note] {
        let words = query.split(whereSeparator: \.isWhitespace)
        return notesByDate.filter { item in
            if let folder, item.folder != folder { return false }
            return words.allSatisfy { word in
                item.text.range(of: word, options: [.caseInsensitive, .diacriticInsensitive]) != nil
            }
        }
    }

    /// Starts a blank note and puts it on the page. A note with nothing in it
    /// is used again instead of adding another.
    func newNote(in folder: String? = nil) {
        guard micState == .idle else { return }
        startBlank(in: folder, send: true)
    }

    /// Puts another note on the page, and on the reader.
    func openNote(_ id: UUID) {
        guard micState == .idle, id != currentID,
              let found = notes.first(where: { $0.id == id }) else { return }
        dropCurrentIfEmpty()
        show(found, send: true)
    }

    func deleteNote(_ id: UUID) {
        guard let index = notes.firstIndex(where: { $0.id == id }) else { return }
        guard id == currentID else {
            notes.remove(at: index)
            scheduleSave()
            return
        }
        guard micState == .idle else { return }
        notes.remove(at: index)
        if let next = notesByDate.first {
            show(next, send: true)
        } else {
            let blank = Note(text: "")
            notes = [blank]
            show(blank, send: true)
        }
    }

    /// Files a note in a folder; nil or an empty name takes it out of its folder.
    func move(_ id: UUID, to folder: String?) {
        guard let index = notes.firstIndex(where: { $0.id == id }) else { return }
        let name = folder?.trimmingCharacters(in: .whitespacesAndNewlines) ?? ""
        notes[index].folder = name.isEmpty ? nil : name
        scheduleSave()
    }

    /// Writes the notes file now. Called when the app leaves the foreground.
    func saveNow() {
        saveTask?.cancel()
        saveTask = nil
        NoteStore.save(notes)
    }

    /// Writes the notes file a moment from now, so a run of changes is one write.
    private func scheduleSave() {
        saveTask?.cancel()
        saveTask = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(400))
            guard !Task.isCancelled else { return }
            self?.saveNow()
        }
    }

    /// The page's text goes into the list.
    private func keepCurrent() {
        guard let index = notes.firstIndex(where: { $0.id == currentID }),
              notes[index].text != note else { return }
        notes[index].text = note
        notes[index].modified = Date()
        scheduleSave()
    }

    /// A note that was started and left empty doesn't stay in the list.
    private func dropCurrentIfEmpty() {
        guard note.isEmpty, notes.count > 1 else { return }
        notes.removeAll { $0.id == currentID }
    }

    private func startBlank(in folder: String? = nil, send: Bool) {
        if note.isEmpty {
            if let folder, let index = notes.firstIndex(where: { $0.id == currentID }) {
                notes[index].folder = folder
                scheduleSave()
            }
            return
        }
        let blank = Note(text: "", folder: folder)
        notes.append(blank)
        show(blank, send: send)
    }

    /// Puts a note on the page. With `send` the reader gets it too; without,
    /// the reader already has it.
    private func show(_ item: Note, send: Bool) {
        titleIfNeeded(currentID)    // the note being left gets its title
        partial = ""
        lastPhrase = nil
        canUndo = false
        currentID = item.id
        defaults.set(item.id.uuidString, forKey: Keys.currentNote)
        if note != item.text {
            if send { wantFreshPage() }
            loading = !send
            note = item.text
            loading = false
        }
        scheduleSave()
    }

    /// The reader has a different note on its page: one started or opened on
    /// the reader itself. The phone follows without losing the note it had
    /// open. It opens its own copy if it has one, and otherwise adds the
    /// reader's as a new note. With `unknownOnly`, a note this phone already
    /// has is left where it is.
    private func followReader(unknownOnly: Bool = false) async {
        let client = self.client
        let version = noteVersion
        guard let fetched = try? await client.note() else { return }
        // Don't act on a delayed answer once there is newer typing or dictation.
        guard client === self.client, version == noteVersion, micState == .idle, !unsent else { return }
        let page = fetched.trimmingCharacters(in: .whitespacesAndNewlines)
        if page == asOnReader(note) { return }
        if page.isEmpty {
            if !unknownOnly { startBlank(send: false) }
            return
        }
        if let match = notes.first(where: { asOnReader($0.text) == page }) {
            if !unknownOnly {
                dropCurrentIfEmpty()
                show(match, send: false)
            }
            return
        }
        if note.isEmpty {
            loading = true
            note = fetched
            loading = false
        } else {
            let added = Note(text: fetched)
            notes.append(added)
            show(added, send: false)
        }
    }

    /// A note as the reader holds it: shaped for its fonts, and only the end
    /// of a long one.
    private func asOnReader(_ text: String) -> String {
        let shaped = ReaderText.forReader(text, accents: readerDrawsAccents)
        return ReaderText.tail(shaped, maxCount: ReaderClient.maxNoteCharacters)
            .trimmingCharacters(in: .whitespacesAndNewlines)
    }

    // MARK: The reader's timer and drawing

    /// The reader's timer, as last heard.
    enum TimerState: Equatable {
        case none
        case running(ends: Date)
        case paused(remaining: TimeInterval)
        case finished
    }

    @Published private(set) var timerState: TimerState = .none
    /// The reader's drawing, once the Draw tab has asked for it.
    @Published private(set) var sketch: UIImage?
    /// Goes up each time `sketch` is fetched again.
    @Published private(set) var sketchVersion = 0
    /// True when the reader's firmware takes strokes drawn on the phone.
    @Published private(set) var readerTakesStrokes = false
    /// Strokes drawn here that the reader's page doesn't show yet.
    @Published private(set) var strokesInFlight = 0
    private var strokeTask: Task<Void, Never>?  // the last stroke on its way; the next waits for it
    private var sketchOpened = false            // Draw has been put on the reader's screen for this visit

    private var watchingSketch = false
    private var sketchRev: Int?         // the reader's sketch.rev, as last seen
    private var shownSketchRev: Int?    // the rev of the drawing in `sketch`

    private func takeTimer(_ heard: ReaderStatus.Countdown?) {
        var next = TimerState.none
        if let heard, heard.active == true {
            let remaining = max(0, (heard.remainingMs ?? 0) / 1000)
            if heard.finished == true {
                next = .finished
            } else if heard.running == true {
                let ends = Date().addingTimeInterval(remaining)
                // The same countdown heard again keeps its end, so the clock doesn't jump.
                if case .running(let old) = timerState, abs(old.timeIntervalSince(ends)) < 2 {
                    next = timerState
                } else {
                    next = .running(ends: ends)
                }
            } else {
                next = .paused(remaining: remaining)
            }
        }
        if next != timerState {
            timerState = next
        }
    }

    /// Tells the reader's timer what to do: "start" (with seconds), "pause",
    /// "resume", "add" (with seconds) or "cancel".
    func timer(_ action: String, seconds: Int? = nil) {
        guard isConnected else { return }
        let client = self.client
        Task { [weak self] in
            let status = try? await client.timer(action, seconds: seconds)
            guard let self, self.client === client else { return }
            if let status {
                self.takeTimer(status.timer)
            } else {
                self.problem = "The reader didn't answer. Check it is on and try again."
            }
        }
    }

    /// The Draw tab is showing, or has gone: the reader's drawing is kept up
    /// to date only while it is.
    func watchSketch(_ on: Bool) {
        watchingSketch = on
        sketchOpened = false
        if on {
            Task { await loadSketch() }
        }
    }

    private func loadSketch() async {
        guard isConnected else { return }
        let client = self.client
        let rev = sketchRev
        guard let data = try? await client.sketchImage(), client === self.client,
              let image = UIImage(data: data) else { return }
        sketch = image
        shownSketchRev = rev
        sketchVersion += 1
    }

    /// Sends a stroke drawn on the phone to the reader's page. The points are
    /// in the reader's screen pixels (800 by 480). Strokes go one after
    /// another, and a long one goes in pieces that undo as one.
    func draw(_ points: [CGPoint]) {
        guard isConnected, readerTakesStrokes, !points.isEmpty else { return }
        let client = self.client
        let flat = points.flatMap { [Int($0.x.rounded()), Int($0.y.rounded())] }
        let openFirst = !sketchOpened
        sketchOpened = true
        strokesInFlight += 1
        let before = strokeTask
        strokeTask = Task { [weak self] in
            await before?.value
            var failed = false
            do {
                if openFirst {
                    try await client.sketch("open")     // Draw on the reader's screen
                }
                var start = 0
                while start < flat.count {
                    let end = min(flat.count, start + 240)
                    // A piece starts on the last point of the one before, so they meet.
                    let piece = Array(flat[max(0, start - 2)..<end])
                    try await client.stroke(piece, join: start > 0)
                    start = end
                }
            } catch {
                failed = true
            }
            guard let self else { return }
            self.strokesInFlight -= 1
            guard self.client === client else { return }
            if failed {
                self.problem = "The reader didn't take that stroke. Check it is on and try again."
            }
            await self.loadSketch()
        }
    }

    /// "clear", "undo" or "open" (show Draw on the reader's screen).
    func sketchCommand(_ command: String) {
        guard isConnected else { return }
        let client = self.client
        Task { [weak self] in
            try? await client.sketch(command)
            guard let self, self.client === client else { return }
            await self.loadSketch()
        }
    }

    // MARK: Writing help

    /// The title written or typed for the note on the page, if it has one.
    var currentHeading: String? {
        notes.first { $0.id == currentID }?.heading
    }

    /// The note on the page as it was before the last tidy-up.
    var currentOriginal: String? {
        notes.first { $0.id == currentID }?.original
    }

    /// Looks again at whether this iPhone has the language model.
    func checkScribe() {
        let has = Scribe.isAvailable
        if has != hasScribe { hasScribe = has }
    }

    /// Rewrites the note on the page. The text it replaces is kept as the original.
    func tidy(_ style: Scribe.Style) {
        guard micState == .idle, !scribeBusy, !note.isEmpty else { return }
        let id = currentID
        let before = note
        scribeBusy = true
        Task { [weak self] in
            var result: String?
            var failure: Error?
            do {
                result = try await Scribe.tidy(before, style: style)
            } catch {
                failure = error
            }
            guard let self else { return }
            self.scribeBusy = false
            // The note moved on while the phone was thinking.
            guard self.currentID == id, self.note == before else { return }
            guard let result, !result.isEmpty else {
                self.problem = Scribe.message(for: failure)
                return
            }
            if let index = self.notes.firstIndex(where: { $0.id == id }) {
                self.notes[index].original = before
            }
            self.note = result      // didSet keeps it and sends it to the reader
            self.titleIfNeeded(id)
        }
    }

    /// Puts back the text from before the last tidy-up.
    func restoreOriginal() {
        guard micState == .idle,
              let index = notes.firstIndex(where: { $0.id == currentID }),
              let original = notes[index].original else { return }
        notes[index].original = nil
        note = original
        scheduleSave()
    }

    /// Looks for to-dos in the note on the page. What it finds waits in
    /// `foundTasks` for a yes.
    func findTasks() {
        guard !scribeBusy, !note.isEmpty else { return }
        let text = note
        scribeBusy = true
        Task { [weak self] in
            var found: [String] = []
            var failure: Error?
            do {
                found = try await Scribe.tasks(in: text)
            } catch {
                failure = error
            }
            guard let self else { return }
            self.scribeBusy = false
            if let failure {
                self.problem = Scribe.message(for: failure)
                return
            }
            var seen = Set(self.tasks.map { $0.t.lowercased() })
            var fresh: [String] = []
            for item in found {
                let task = item.trimmingCharacters(in: .whitespacesAndNewlines)
                if !task.isEmpty, seen.insert(task.lowercased()).inserted {
                    fresh.append(task)
                }
            }
            if fresh.isEmpty {
                self.problem = "No new to-dos found in this note."
            } else {
                self.foundTasks = fresh
            }
        }
    }

    /// Adds the chosen to-dos to the task list, and so to the reader.
    func addFound(_ chosen: [String]) {
        for item in chosen {
            addTask(item)
        }
        foundTasks = nil
    }

    /// Sets a note's title; an empty one goes back to its first line.
    func rename(_ id: UUID, to title: String) {
        guard let index = notes.firstIndex(where: { $0.id == id }) else { return }
        let trimmed = title.trimmingCharacters(in: .whitespacesAndNewlines)
        notes[index].heading = trimmed.isEmpty ? nil : trimmed
        scheduleSave()
    }

    /// Has the phone write a short title for a note that has enough in it to
    /// name and no title yet. One note at a time.
    private func titleIfNeeded(_ id: UUID) {
        guard hasScribe, !titling,
              let item = notes.first(where: { $0.id == id }), item.heading == nil,
              item.text.split(whereSeparator: \.isWhitespace).count >= 12 else { return }
        titling = true
        let text = item.text
        Task { [weak self] in
            let title = try? await Scribe.title(for: text)
            guard let self else { return }
            self.titling = false
            guard let title, !title.isEmpty,
                  let index = self.notes.firstIndex(where: { $0.id == id }),
                  self.notes[index].heading == nil else { return }
            self.notes[index].heading = title
            self.scheduleSave()
        }
    }

    // MARK: In and out

    /// From the Action Button, Siri or the Shortcuts app: a fresh note, listening.
    func startCapture() {
        guard micState == .idle else { return }
        newNote()
        toggleMic()
    }

    /// Brings text and Markdown files in as notes, and says how many came in.
    func importFiles(_ urls: [URL], into folder: String?) -> Int {
        var count = 0
        for url in urls {
            let scoped = url.startAccessingSecurityScopedResource()
            defer {
                if scoped { url.stopAccessingSecurityScopedResource() }
            }
            guard let data = try? Data(contentsOf: url), data.count <= 1_000_000 else { continue }
            let text = String(decoding: data, as: UTF8.self)
                .trimmingCharacters(in: .whitespacesAndNewlines)
            guard !text.isEmpty else { continue }
            notes.append(Note(text: text, folder: folder))
            count += 1
        }
        if count > 0 {
            saveNow()
        }
        return count
    }

    /// Every note as a Markdown file, ready for the share sheet.
    func exportAll() -> [URL] {
        NoteFile.writeAll(notes.filter { !$0.text.isEmpty })
    }

    // MARK: Tasks

    func addTask(_ text: String) {
        let text = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !text.isEmpty, tasks.count < ReaderClient.maxTasks else { return }
        tasks.append(ReaderTask(t: text, d: false))
    }

    func renameTask(_ id: UUID, to text: String) {
        let title = text.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !title.isEmpty, let index = tasks.firstIndex(where: { $0.id == id }) else { return }
        tasks[index].t = title
    }

    func toggleTask(_ id: UUID) {
        guard let index = tasks.firstIndex(where: { $0.id == id }) else { return }
        tasks[index].d.toggle()
    }

    func clearFinishedTasks() {
        tasks.removeAll { $0.d }
    }

    private func tasksChanged(from old: [ReaderTask]) {
        guard tasks != old else { return }
        if let data = try? JSONEncoder().encode(tasks) {
            defaults.set(data, forKey: Keys.tasks)
        }
        taskVersion += 1
        guard !loadingTasks else { return }
        tasksUnsent = true
        // A short pause, so several quick changes go out as one.
        tasksPush?.cancel()
        tasksPush = Task { [weak self] in
            try? await Task.sleep(nanoseconds: 400_000_000)
            guard !Task.isCancelled else { return }
            self?.tasksPush = nil  // Once started, let the request finish.
            await self?.pushTasks()
        }
    }

    private func pushTasks() async {
        guard isConnected, tasksUnsent, !pushingTasks else { return }
        let client = self.client
        let version = taskVersion
        pushingTasks = true
        defer { pushingTasks = false }
        do {
            try await client.setTasks(tasks, accents: readerDrawsAccents)
            guard self.client === client, taskVersion == version else { return }
            tasksUnsent = false
            markTasksSynced()
        } catch {
            if self.client === client { taskSyncFailed = true }
        }
    }

    /// Notes the time, at most every 20 seconds, so the Tasks screen isn't
    /// redrawn each time the reader is checked.
    private func markTasksSynced() {
        if taskSyncFailed { taskSyncFailed = false }
        let now = Date()
        if let last = tasksSyncedAt, now.timeIntervalSince(last) < 20 {
            return
        }
        tasksSyncedAt = now
    }

    private func loadTasks(justConnected: Bool) async {
        let client = self.client
        let version = taskVersion
        let fetched = try? await client.tasks()
        guard client === self.client, !tasksUnsent, version == taskVersion else { return }
        guard let fetched else {
            taskSyncFailed = true
            return
        }
        markTasksSynced()
        // A reader with no tasks meeting a phone that has some. On connecting,
        // the phone's go to the reader: it is new, or was wiped. While
        // connected, an empty list means the tasks were cleared on the reader
        // or by another phone, so this one follows and they don't come back.
        if fetched.isEmpty && !tasks.isEmpty && justConnected {
            tasksUnsent = true
            await pushTasks()
            return
        }
        // Keep each row's identity where the text is unchanged, so the list doesn't jump.
        var merged: [ReaderTask] = []
        for (index, item) in fetched.enumerated() {
            var task = item
            if index < tasks.count, tasks[index].t == item.t {
                task.id = tasks[index].id
            }
            merged.append(task)
        }
        loadingTasks = true
        tasks = merged
        loadingTasks = false
    }

    // MARK: Names and words

    func addCorrection(heard: String, meant: String) {
        let heard = heard.trimmingCharacters(in: .whitespacesAndNewlines)
        let meant = meant.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !heard.isEmpty, !meant.isEmpty else { return }
        var list = corrections.filter { $0.heard.caseInsensitiveCompare(heard) != .orderedSame }
        list.append(Correction(heard: heard, meant: meant))
        corrections = list
    }

    private func saveCorrections() {
        if let data = try? JSONEncoder().encode(corrections) {
            defaults.set(data, forKey: Keys.corrections)
        }
    }

    // MARK: Sending

    private func noteChanged(from old: String) {
        guard note != old else { return }
        noteVersion += 1
        if let last = lastPhrase, note != last.after {
            lastPhrase = nil
        }
        canUndo = lastPhrase != nil
        keepCurrent()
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

    /// Asks for the next send to start on a page of its own on the reader.
    private func wantFreshPage() {
        freshPage = true
        freshPageStamp += 1
    }

    /// Newest text wins: one request at a time, and anything that changes while
    /// a request is in flight replaces whatever was waiting.
    private func push() {
        if !unsent { unsent = true }
        guard isConnected || sending else { return }
        pending = textForReader
        if !sending {
            pump()
        }
    }

    private func pump() {
        guard let text = pending else { return }
        guard isConnected else {
            pending = nil
            return
        }
        pending = nil
        sending = true
        let client = self.client
        let accents = readerDrawsAccents
        let fresh = freshPage && !text.isEmpty
        let stamp = freshPageStamp
        Task { [weak self] in
            var failure: Error?
            do {
                // Another note is about to go on the reader's page. If that
                // page is one of the reader's saved notes, the reader would
                // save this note over it a few seconds later. An empty page
                // makes the reader let go of the saved note first.
                if fresh, let status = try? await client.status(), (status.note?.id ?? 0) != 0 {
                    try await client.setNote("", accents: accents)
                }
                try await client.setNote(text, accents: accents)
            } catch {
                failure = error
            }
            guard let self else { return }
            self.sending = false
            guard client === self.client else {
                self.pending = nil
                if self.unsent && self.isConnected { self.push() }
                return
            }
            if failure == nil {
                if self.freshPageStamp == stamp { self.freshPage = false }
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
                    self.linkFailure = (failure as? URLError)?.code
                }
            }
        }
    }
}

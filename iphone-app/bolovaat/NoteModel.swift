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

    /// A search of this Wi-Fi for a reader.
    enum Search: Equatable {
        case idle
        case running(Double)    // how far through the network, 0 to 1
        case found(String)
        case notFound
        case noWiFi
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

    /// True when the reader's firmware keeps more than one note.
    @Published private(set) var readerKeepsNotes = false
    /// The reader's saved notes, newest first.
    @Published private(set) var savedNotes: [SavedNote] = []
    /// The saved note on the reader's page; 0 when the page isn't saved yet.
    @Published private(set) var currentSavedID = 0
    /// True when the page is a saved note and its saved copy is up to date.
    @Published private(set) var noteIsSaved = false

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
        static let note = "note"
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
    private var readerNotesMark: String?    // id, rev, saved and count from /status, as last seen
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
        loading = true
        note = defaults.string(forKey: Keys.note) ?? ""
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
            // The reader swapped its page for another note (its + button, or a
            // saved note's tile). Take the reader's page, or the next words
            // from this phone would write the old note over the new one.
            let rev = status.note?.rev
            let swapped = wasConnected && rev != nil && readerNoteRev != nil && rev != readerNoteRev
            readerNoteRev = rev
            if swapped && micState == .idle && !unsent && previousVersion == noteVersion {
                await loadFromReader()
            }

            guard self.client === client else { return }
            // Saved notes: refresh the list whenever the reader says anything about them changed.
            readerKeepsNotes = status.note != nil
            currentSavedID = status.note?.id ?? 0
            noteIsSaved = !unsent && previousVersion == noteVersion && status.note?.saved == true
            if let n = status.note {
                let mark = "\(n.id ?? 0)-\(n.rev ?? 0)-\(n.saved ?? false)-\(n.count ?? 0)"
                if mark != readerNotesMark {
                    readerNotesMark = mark
                    await loadSavedNotes()
                }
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
                    push()                      // the reader missed something while it was away
                } else if note.isEmpty && previousVersion == noteVersion && micState == .idle {
                    await loadFromReader()      // start from what the reader already has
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
        readerNotesMark = nil
        savedNotes = []
        tasksSyncedAt = nil
        taskSyncFailed = false
        link = .checking
        Task { await refresh() }
    }

    /// Replaces the note on the phone with the one saved on the reader.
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

    /// Called when the app leaves the foreground. v1 doesn't listen in the background.
    func pause(cancelPreparation: Bool = false) {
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

    // MARK: Saved notes

    private func loadSavedNotes() async {
        let client = self.client
        if let list = try? await client.savedNotes(), client === self.client {
            take(list)
        }
    }

    private func take(_ list: SavedNotes) {
        savedNotes = list.notes
        currentSavedID = list.current ?? 0
        noteIsSaved = !unsent && list.saved == true
        if let rev = list.rev {
            readerNoteRev = rev     // a swap this phone asked for is not news
        }
    }

    /// Waits until the reader has the latest words, so that it keeps or swaps
    /// the right page.
    private func settle() async -> Bool {
        if unsent && !sending && isConnected { push() }
        for _ in 0..<40 where sending || pending != nil {
            try? await Task.sleep(for: .milliseconds(100))
        }
        // Never swap pages if the write failed or timed out.
        return !unsent && isConnected && micState == .idle
    }

    private func notesCommand(_ path: String, reload: Bool) {
        Task { [weak self] in
            guard let self else { return }
            let client = self.client
            guard await self.settle(), self.client === client else {
                self.problem = "Your note is still on this iPhone. Wait for the reader to sync and try again."
                return
            }
            let version = self.noteVersion
            do {
                let list = try await client.notesCommand(path)
                guard self.client === client else { return }
                self.take(list)
                if reload && version == self.noteVersion {
                    await self.loadFromReader()
                }
            } catch ReaderError.http(507) {
                self.problem = "The reader's saved notes are full. Delete one to make room."
            } catch {
                self.problem = "The reader didn't answer. Check it is on and try again."
            }
        }
    }

    /// Keeps the note in the reader's saved notes.
    func saveNote() { notesCommand("/notes/save", reload: false) }

    /// Keeps the note, then starts a blank one.
    func newNote() { notesCommand("/notes/new", reload: true) }

    /// Keeps the note, then opens a saved one to carry on with.
    func openSavedNote(_ id: Int) { notesCommand("/notes/open?id=\(id)", reload: true) }

    func deleteSavedNote(_ id: Int) { notesCommand("/notes/delete?id=\(id)", reload: id == currentSavedID) }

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
        if !unsent { unsent = true }
        if noteIsSaved { noteIsSaved = false }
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
        Task { [weak self] in
            var failure: Error?
            do {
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

import SwiftUI
import UIKit
import UniformTypeIdentifiers

/// The app's colours, taken from the drawing on bolovaat.com: a pale blush
/// page, charcoal ink, and beads in clay, sage and ivory. Each one has a
/// second value for Dark Mode.
private enum Brand {
    /// The screen behind everything.
    static let paper = pair(light: 0xF1E4DC, dark: 0x171311)
    /// The note, the chips and the round buttons.
    static let card = pair(light: 0xFBF6F2, dark: 0x241E1B)
    /// Small fills that sit inside a card.
    static let well = pair(light: 0xE9DACF, dark: 0x322A26)
    static let ink = pair(light: 0x3A322E, dark: 0xF1E4DC)
    static let graphite = pair(light: 0x6B5D54, dark: 0xB9AA9F)
    static let faint = pair(light: 0x8E7F74, dark: 0x85776E)
    /// Clay, dark enough to read as text and icons.
    static let accent = pair(light: 0x96522F, dark: 0xDFA084)
    static let shadow = Color(hex: 0x6B4533)

    private static func pair(light: UInt32, dark: UInt32) -> Color {
        Color(uiColor: UIColor { traits in
            UIColor(hex: traits.userInterfaceStyle == .dark ? dark : light)
        })
    }
}

private extension UIColor {
    convenience init(hex: UInt32) {
        self.init(red: CGFloat((hex >> 16) & 0xFF) / 255,
                  green: CGFloat((hex >> 8) & 0xFF) / 255,
                  blue: CGFloat(hex & 0xFF) / 255,
                  alpha: 1)
    }
}

private extension Color {
    init(hex: UInt32) {
        self.init(uiColor: UIColor(hex: hex))
    }
}

/// A bead's three shades: where the light lands, its own colour, and its
/// shaded side.
private struct BeadTone {
    let light: Color
    let base: Color
    let deep: Color

    init(_ light: UInt32, _ base: UInt32, _ deep: UInt32) {
        self.light = Color(hex: light)
        self.base = Color(hex: base)
        self.deep = Color(hex: deep)
    }

    static let clay = BeadTone(0xEDB49C, 0xCE8C6D, 0xA45F40)
    static let sage = BeadTone(0xCDC8B0, 0xA89E81, 0x7F7756)
    static let ivory = BeadTone(0xFBF3EB, 0xEBD9CA, 0xCDB29A)
    static let amber = BeadTone(0xF0C99F, 0xDFAB82, 0xBF8254)
    /// For a reader that isn't there, or isn't known yet.
    static let stone = BeadTone(0xD9CEC5, 0xB9ABA0, 0x94857A)
    /// The mic button: clay deep enough for a white symbol to show on it.
    static let mic = BeadTone(0xE9AC8D, 0xBA6746, 0x88442C)
    static let recording = BeadTone(0xE38A70, 0xB64B34, 0x812F20)
    static let cocoa = BeadTone(0x938279, 0x604E45, 0x392E28)
}

/// A soft light falls across the beads from the upper left.
private struct Bead: View {
    let tone: BeadTone
    let size: CGFloat

    var body: some View {
        ZStack {
            Circle()
                .fill(RadialGradient(colors: [tone.light, tone.base, tone.deep],
                                     center: UnitPoint(x: 0.34, y: 0.28),
                                     startRadius: size * 0.04,
                                     endRadius: size * 0.78))
            if size < 40 {
                Circle()
                    .fill(Color.white.opacity(0.7))
                    .frame(width: size * 0.22, height: size * 0.22)
                    .offset(x: -size * 0.17, y: -size * 0.2)
            }
        }
        .frame(width: size, height: size)
        .shadow(color: Brand.shadow.opacity(0.28), radius: size * 0.1, x: 0, y: size * 0.07)
    }
}

/// Puts the keyboard away, whichever field has it. The Done button above the
/// keyboard uses this, so it works on every screen and not only on the note.
@MainActor
private func hideKeyboard() {
    UIApplication.shared.sendAction(#selector(UIResponder.resignFirstResponder),
                                    to: nil, from: nil, for: nil)
}

/// A round button face with a soft shadow, as on the main screen.
private struct RoundIcon: View {
    let symbol: String
    var size: CGFloat = 54

    var body: some View {
        Image(systemName: symbol)
            .font(.system(size: size * 0.36, weight: .medium))
            .foregroundStyle(Brand.ink)
            .frame(width: size, height: size)
            .background(Brand.card, in: Circle())
            .shadow(color: Brand.shadow.opacity(0.16), radius: 8, x: 0, y: 2)
    }
}

/// The idle illustration uses the app icon's bead colours. It stays still
/// so only real microphone input drives the live waveform.
private struct EmptyNote: View {
    private static let columns: [(Int, BeadTone)] = [
        (1, .ivory), (2, .sage), (3, .clay), (2, .ivory), (4, .sage),
        (6, .clay), (8, .cocoa), (5, .sage), (3, .ivory), (5, .clay),
        (3, .sage), (2, .clay), (1, .ivory)
    ]

    var body: some View {
        ViewThatFits(in: .vertical) {
            VStack(spacing: 30) {
                HStack(spacing: 5) {
                    ForEach(Self.columns.indices, id: \.self) { index in
                        let (count, tone) = Self.columns[index]
                        VStack(spacing: 1) {
                            ForEach(0..<count, id: \.self) { _ in
                                Bead(tone: tone, size: 12)
                            }
                        }
                        .padding(.vertical, count == 1 ? 0 : 6)
                        .background { Capsule().fill(tone.deep.opacity(0.6)).frame(width: 2) }
                    }
                }
                .accessibilityHidden(true)
                prompt
            }
            prompt
            Text("Tap to type").foregroundStyle(Brand.graphite)
        }
        .multilineTextAlignment(.center)
        .padding(16)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    private var prompt: some View {
        VStack(spacing: 7) {
            Text("What’s on your mind?")
                .font(.system(.title2, design: .rounded, weight: .bold))
                .foregroundStyle(Brand.ink)
            Text("Tap the mic to speak or tap here to type.")
                .font(.subheadline)
                .foregroundStyle(Brand.graphite)
        }
        .fixedSize(horizontal: false, vertical: true)
    }
}

struct ContentView: View {
    @State private var copied = false
    @Environment(\.dynamicTypeSize) private var typeSize
    @StateObject private var model = NoteModel()
    @Environment(\.scenePhase) private var scenePhase
    @FocusState private var editing: Bool
    @State private var showSettings = false
    @State private var showReader = false
    @State private var showAllNotes = false
    @State private var filing: Filing?
    @State private var sharing: Shared?
    @State private var showOriginal = false
    @State private var tab = 0

    var body: some View {
        TabView(selection: $tab) {
            notesTab
                .tabItem { Label("Notes", systemImage: "note.text") }
                .tag(0)
            TasksView(model: model)
                .tabItem { Label("Tasks", systemImage: "checklist") }
                .tag(1)
            TimerView(model: model)
                .tabItem { Label("Timer", systemImage: "timer") }
                .tag(2)
            DrawView(model: model)
                .tabItem { Label("Draw", systemImage: "scribble") }
                .tag(3)
        }
        .tint(Brand.accent)
        .task {
            await model.run()
        }
        .onAppear {
            capture()
        }
        .onReceive(NotificationCenter.default.publisher(for: QuickCapture.asked)) { _ in
            capture()
        }
        .onChange(of: scenePhase) { _, phase in
            if phase != .active {
                model.pause(cancelPreparation: phase == .background)
            } else {
                model.checkScribe()
                capture()
            }
        }
        .onChange(of: model.micState) { _, state in
            copied = false
            // Keep the screen on while listening.
            UIApplication.shared.isIdleTimerDisabled = (state == .listening)
        }
    }

    /// "Start a note" was asked for from outside the app: go to the Notes
    /// screen, start a fresh note and listen. It waits until the app is in
    /// front, because the mic can't start before that.
    private func capture() {
        guard QuickCapture.pending, scenePhase == .active else { return }
        QuickCapture.pending = false
        showSettings = false
        showReader = false
        showAllNotes = false
        editing = false
        tab = 0
        Task {
            // Give the Notes screen a moment to come back to the front.
            try? await Task.sleep(for: .milliseconds(400))
            model.startCapture()
        }
    }

    private var notesTab: some View {
        NavigationStack {
            VStack(spacing: 14) {
                header
                if !editing && !(typeSize.isAccessibilitySize && model.micState != .idle) { readerCard }
                if showsNoteBar {
                    noteBar
                }
                noteCard
                if let problem = model.problem {
                    problemBanner(problem)
                }
                // While the keyboard is up, the note gets the room.
                if !editing {
                    controls
                }
            }
            .padding(.horizontal, 20)
            .padding(.top, 8)
            .padding(.bottom, 8)
            .background(Brand.paper.ignoresSafeArea())
            .onDisappear {
                editing = false
                model.pause(cancelPreparation: true)
            }
            .toolbar(.hidden, for: .navigationBar)
            .toolbar {
                // This bar also shows above the keyboard on the screens pushed
                // from here (reader address, names and words), so Done has to
                // close whichever field is open.
                ToolbarItemGroup(placement: .keyboard) {
                    Spacer()
                    Button("Done") {
                        editing = false
                        hideKeyboard()
                    }
                }
            }
            .navigationDestination(isPresented: $showSettings) {
                SettingsView(model: model)
            }
            .navigationDestination(isPresented: $showReader) {
                ReaderSetupView(model: model)
            }
            .navigationDestination(isPresented: $showAllNotes) {
                NotesListView(model: model)
            }
            .sheet(item: $filing) { target in
                FolderPicker(folders: model.folders, current: target.folder) { name in
                    model.move(target.id, to: name)
                }
            }
            .sheet(item: $sharing) { shared in
                ActivityView(items: shared.items)
                    .presentationDetents([.medium, .large])
                    .ignoresSafeArea()
            }
            .sheet(isPresented: $showOriginal) {
                OriginalView(text: model.currentOriginal ?? "") {
                    model.restoreOriginal()
                }
            }
            .sheet(isPresented: Binding(
                get: { model.foundTasks != nil },
                set: { if !$0 { model.foundTasks = nil } }
            )) {
                FoundTasksView(found: model.foundTasks ?? []) { chosen in
                    model.addFound(chosen)
                }
            }
        }
    }

    // MARK: Notes bar

    /// All notes, the folder, and New note. A first, empty note has the
    /// screen to itself.
    private var showsNoteBar: Bool {
        !editing && model.micState == .idle && (model.notes.count > 1 || !model.note.isEmpty)
    }

    private var noteBar: some View {
        HStack(spacing: 8) {
            Button {
                showAllNotes = true
            } label: {
                Label("All notes", systemImage: "list.bullet")
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.ink)
                    .padding(.horizontal, 12)
                    .padding(.vertical, 8)
                    .background(Brand.card, in: Capsule())
                    .fixedSize()
            }
            .buttonStyle(.plain)
            Button {
                filing = Filing(id: model.currentID, folder: model.currentFolder)
            } label: {
                Label(model.currentFolder ?? "Folder",
                      systemImage: model.currentFolder == nil ? "folder" : "folder.fill")
                    .lineLimit(1)
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.ink)
                    .padding(.horizontal, 12)
                    .padding(.vertical, 8)
                    .background(Brand.card, in: Capsule())
            }
            .buttonStyle(.plain)
            .accessibilityLabel(model.currentFolder.map { "Folder: \($0)" } ?? "Choose a folder")
            Spacer(minLength: 4)
            Button {
                model.newNote()
            } label: {
                Label("New note", systemImage: "plus")
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.paper)
                    .padding(.horizontal, 12)
                    .padding(.vertical, 8)
                    .background(Brand.ink, in: Capsule())
                    .fixedSize()
            }
            .buttonStyle(.plain)
            .disabled(model.note.isEmpty)
        }
        .labelStyle(NoteActionStyle(compact: typeSize >= .xxLarge))
        .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
    }

    private struct NoteActionStyle: LabelStyle {
        let compact: Bool

        func makeBody(configuration: Configuration) -> some View {
            HStack(spacing: 6) {
                configuration.icon
                if !compact { configuration.title }
            }
            .frame(minWidth: 24, minHeight: 24)
            .accessibilityRepresentation { configuration.title }
        }
    }

    // MARK: Header

    private var header: some View {
        HStack(spacing: 10) {
            Bead(tone: .clay, size: 19)
            Text("bolovaat")
                .font(.system(size: 34, weight: .bold, design: .rounded))
                .foregroundStyle(Brand.ink)
                .accessibilityAddTraits(.isHeader)
            Spacer()
            Button {
                editing = false
                showSettings = true
            } label: {
                RoundIcon(symbol: "gearshape", size: 48)
            }
            .buttonStyle(.plain)
            .accessibilityLabel("Settings")
        }
    }

    // MARK: Reader status

    /// The reader is optional. This card says how it is doing in a few words
    /// and opens the reader screen, which does the finding and the fixing.
    private var readerCard: some View {
        Button {
            editing = false
            showReader = true
        } label: {
            HStack(spacing: 10) {
                Image(systemName: "ipad")
                    .font(.body.weight(.medium))
                    .overlay(alignment: .bottomTrailing) {
                        if model.isConnected || model.hasSeenReader {
                            Bead(tone: statusTone, size: 10).offset(x: 4, y: 2)
                        }
                    }
                Text(statusTitle)
                    .font(.subheadline.weight(.semibold))
                    .lineLimit(2)
                    .minimumScaleFactor(0.8)
                Spacer(minLength: 0)
                if case .connected(let battery?) = model.link {
                    Text("\(battery)%")
                        .font(.footnote.monospacedDigit())
                        .accessibilityLabel("Battery \(battery) percent")
                }
                Image(systemName: "chevron.right")
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.graphite)
            }
            .foregroundStyle(Brand.ink)
            .padding(.horizontal, 16)
            .padding(.vertical, 6)
            .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
            .frame(minHeight: 48)
            .frame(maxWidth: .infinity)
            .background(statusTone.base.opacity(0.2),
                        in: RoundedRectangle(cornerRadius: 18, style: .continuous))
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityHint("Opens the reader screen")
    }

    private var statusTitle: String {
        switch model.link {
        case .checking:
            return "Looking for your reader"
        case .offline:
            return model.hasSeenReader ? "Reader offline" : "Connect an e-ink reader"
        case .connected:
            return "Reader connected"
        }
    }

    private var statusTone: BeadTone {
        switch model.link {
        case .checking: return .stone
        case .offline: return model.hasSeenReader ? .amber : .stone
        case .connected: return .sage
        }
    }

    // MARK: The note

    private var noteCard: some View {
        VStack(spacing: 0) {
            if let heading = model.currentHeading, !model.note.isEmpty, !editing {
                Text(heading)
                    .font(.system(.title3, design: .rounded, weight: .bold))
                    .foregroundStyle(Brand.ink)
                    .lineLimit(2)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(.horizontal, 19)
                    .padding(.top, 16)
                    .accessibilityAddTraits(.isHeader)
            }
            if model.micState == .idle {
                editor
            } else {
                liveText
            }
            if model.micState == .listening {
                WaveformView(meter: model.meter)
                    .frame(height: 54)
                    .padding(.horizontal, 20)
                    .padding(.bottom, 10)
            }
            if !model.note.isEmpty && !editing {
                noteFooter
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Brand.card, in: RoundedRectangle(cornerRadius: 26))
        .clipShape(RoundedRectangle(cornerRadius: 26))
        .shadow(color: Brand.shadow.opacity(0.06), radius: 10, y: 4)
    }

    /// Keep actions below the scrollable text so the last line stays visible.
    private var noteFooter: some View {
        let count = model.note.split(whereSeparator: \.isWhitespace).count
        return HStack(spacing: 12) {
            Text(count == 1 ? "1 word" : "\(count) words")
                .foregroundStyle(Brand.graphite)
                .monospacedDigit()
            Spacer(minLength: 0)
            if model.canUndo {
                Button(action: model.undoLastPhrase) {
                    Label("Undo", systemImage: "arrow.uturn.backward")
                        .frame(minHeight: 44)
                }
                .accessibilityLabel("Undo the last phrase")
            }
            if model.micState == .idle {
                if model.currentOriginal != nil {
                    Button {
                        showOriginal = true
                    } label: {
                        Label("Original", systemImage: "clock.arrow.circlepath")
                            .frame(minHeight: 44)
                    }
                    .accessibilityLabel("See what you said before it was tidied")
                }
                if model.scribeBusy {
                    ProgressView()
                        .frame(minWidth: 44, minHeight: 44)
                        .accessibilityLabel("Working on the note")
                } else if model.hasScribe {
                    Menu {
                        ForEach(Scribe.Style.allCases) { style in
                            Button {
                                model.tidy(style)
                            } label: {
                                Label(style.rawValue, systemImage: style.symbol)
                            }
                        }
                        Divider()
                        Button {
                            model.findTasks()
                        } label: {
                            Label("Turn into tasks", systemImage: "checklist")
                        }
                    } label: {
                        Label("Tidy", systemImage: "sparkles")
                            .frame(minHeight: 44)
                    }
                }
                Button {
                    UIPasteboard.general.string = model.note
                    copied = true
                } label: {
                    Label(copied ? "Copied" : "Copy", systemImage: copied ? "checkmark" : "doc.on.doc")
                        .frame(minWidth: 68, minHeight: 44)
                }
                .sensoryFeedback(.success, trigger: copied) { _, new in new }
                .task(id: copied) {
                    guard copied else { return }
                    try? await Task.sleep(for: .seconds(1.5))
                    if !Task.isCancelled { copied = false }
                }
            }
        }
        .font(.footnote.weight(.medium))
        .labelStyle(NoteActionStyle(compact: typeSize >= .xxLarge))
        .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
        .overlay(alignment: .top) { Divider() }
        .padding(.horizontal, 19)
        .padding(.bottom, 4)
    }

    private var editor: some View {
        TextEditor(text: $model.note)
            .focused($editing)
            .font(.title3)
            .foregroundStyle(Brand.ink)
            .lineSpacing(3)
            .scrollContentBackground(.hidden)
            .scrollDismissesKeyboard(.interactively)
            .padding(.horizontal, 14)
            .padding(.vertical, 10)
            .accessibilityLabel("Note")
            .overlay {
                if model.note.isEmpty && !editing {
                    EmptyNote()
                }
            }
            .onChange(of: model.note) { _, _ in copied = false }
    }

    /// Read-only while listening: follows the newest words, with the phrase
    /// still being worked out shown in gray.
    private var liveText: some View {
        ScrollViewReader { proxy in
            ScrollView {
                VStack(alignment: .leading, spacing: 8) {
                    if model.note.isEmpty && model.partial.isEmpty {
                        Text(model.micState == .listening ? "Listening…" : micCaptionText)
                            .foregroundStyle(Brand.graphite)
                    }
                    if !model.note.isEmpty {
                        Text(model.note)
                    }
                    if !model.partial.isEmpty {
                        Text(model.partial)
                            .foregroundStyle(Brand.graphite)
                    }
                    Color.clear
                        .frame(height: 1)
                        .id("end")
                }
                .font(.title3)
                .foregroundStyle(Brand.ink)
                .lineSpacing(3)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(.horizontal, 19)
                .padding(.vertical, 18)
            }
            .onAppear {
                proxy.scrollTo("end", anchor: .bottom)
            }
            .onChange(of: model.note) { _, _ in
                proxy.scrollTo("end", anchor: .bottom)
            }
            .onChange(of: model.partial) { _, _ in
                proxy.scrollTo("end", anchor: .bottom)
            }
        }
    }

    private func problemBanner(_ text: String) -> some View {
        HStack(alignment: .top, spacing: 10) {
            Image(systemName: "exclamationmark.triangle.fill")
                .foregroundStyle(BeadTone.amber.deep)
            Text(text)
                .font(.footnote)
                .frame(maxWidth: .infinity, alignment: .leading)
            Button {
                model.problem = nil
            } label: {
                Image(systemName: "xmark")
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.graphite)
            }
            .buttonStyle(.plain)
            .accessibilityLabel("Dismiss")
        }
        .padding(14)
        .background(BeadTone.amber.base.opacity(0.22),
                    in: RoundedRectangle(cornerRadius: 18, style: .continuous))
    }

    // MARK: Controls

    private var controls: some View {
        VStack(spacing: 10) {
            HStack {
                Button {
                    editing = true
                } label: {
                    RoundIcon(symbol: "keyboard")
                }
                .buttonStyle(.plain)
                .disabled(model.micState != .idle)
                .accessibilityLabel("Type")

                Spacer()
                MicrophoneButton(meter: model.meter, state: model.micState,
                                 download: model.modelDownload, action: model.toggleMic)
                Spacer()

                Menu {
                    Button {
                        sharing = Shared(items: [model.note])
                    } label: {
                        Label("Share the text", systemImage: "text.alignleft")
                    }
                    Button {
                        send(as: "md")
                    } label: {
                        Label("Markdown file (.md)", systemImage: "doc.text")
                    }
                    Button {
                        send(as: "txt")
                    } label: {
                        Label("Text file (.txt)", systemImage: "doc.plaintext")
                    }
                } label: {
                    RoundIcon(symbol: "square.and.arrow.up")
                }
                .buttonStyle(.plain)
                .disabled(model.note.isEmpty || model.micState != .idle)
                .accessibilityLabel("Share the note")
            }
            .padding(.horizontal, 24)

            micCaption
                .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
                .padding(.top, 4)
        }
        .padding(.top, 8)
    }

    /// Hands the note to the share sheet as a file: "md" or "txt".
    private func send(as ext: String) {
        if let url = NoteFile.write(model.note, ext: ext) {
            sharing = Shared(items: [url])
        } else {
            model.problem = "Couldn't make the file. Try again."
        }
    }

    @ViewBuilder
    private var micCaption: some View {
        if model.micState == .listening, let since = model.listeningSince {
            HStack(spacing: 6) {
                Text(since, style: .timer)
                    .monospacedDigit()
                    .fixedSize()
                Text("Listening. Tap to stop.")
            }
            .font(.footnote)
            .foregroundStyle(Brand.graphite)
        } else {
            Text(micCaptionText)
                .font(.footnote)
                .foregroundStyle(Brand.graphite)
                .multilineTextAlignment(.center)
        }
    }

    private var micCaptionText: String {
        switch model.micState {
        case .idle:
            return "Tap to talk"
        case .preparing:
            if let fraction = model.modelDownload {
                let percent = Int((fraction * 100).rounded())
                return "Downloading speech model · \(percent)% · Tap to cancel"
            }
            return "Getting ready. Tap to cancel."
        case .listening:
            return "Listening. Tap to stop."
        case .stopping:
            return "Finishing the last phrase"
        }
    }
}

// MARK: - All notes

/// The note the folder sheet is filing.
private struct Filing: Identifiable {
    let id: UUID
    let folder: String?
}

/// Something handed to the share sheet: the note's text, or a file of it.
private struct Shared: Identifiable {
    let id = UUID()
    let items: [Any]
}

/// The system share sheet. A file handed to it can go to Files, Mail,
/// AirDrop or any app that opens Markdown or text.
private struct ActivityView: UIViewControllerRepresentable {
    let items: [Any]

    func makeUIViewController(context: Context) -> UIActivityViewController {
        UIActivityViewController(activityItems: items, applicationActivities: nil)
    }

    func updateUIViewController(_ controller: UIActivityViewController, context: Context) {}
}

/// Every note on this iPhone, a card each. Tap one to put it on the page and
/// carry on.
struct NotesListView: View {
    @ObservedObject var model: NoteModel
    @Environment(\.dismiss) private var dismiss
    @State private var query = ""
    /// The folder being shown; nil shows every note.
    @State private var folder: String?
    @State private var filing: Filing?
    @State private var sharing: Shared?
    @State private var importing = false
    @State private var renamingID: UUID?
    @State private var newTitle = ""

    private var shown: [Note] {
        model.notes(matching: query, in: folder)
    }

    var body: some View {
        List {
            if !model.folders.isEmpty {
                Section {
                    folderChips
                        .listRowInsets(EdgeInsets())
                        .listRowBackground(Color.clear)
                }
            }
            Section {
                ForEach(shown) { item in
                    Button {
                        model.openNote(item.id)
                        dismiss()
                    } label: {
                        card(item)
                    }
                    .buttonStyle(.plain)
                    .listRowInsets(EdgeInsets(top: 5, leading: 0, bottom: 5, trailing: 0))
                    .listRowBackground(Color.clear)
                    .listRowSeparator(.hidden)
                    .swipeActions(edge: .trailing, allowsFullSwipe: false) {
                        Button(role: .destructive) {
                            model.deleteNote(item.id)
                        } label: {
                            Label("Delete", systemImage: "trash")
                        }
                    }
                    .swipeActions(edge: .leading) {
                        Button {
                            filing = Filing(id: item.id, folder: item.folder)
                        } label: {
                            Label("Folder", systemImage: "folder")
                        }
                        .tint(Brand.accent)
                    }
                    .contextMenu {
                        Button {
                            newTitle = item.heading ?? ""
                            renamingID = item.id
                        } label: {
                            Label("Title", systemImage: "pencil")
                        }
                        Button {
                            filing = Filing(id: item.id, folder: item.folder)
                        } label: {
                            Label("Folder", systemImage: "folder")
                        }
                        Button(role: .destructive) {
                            model.deleteNote(item.id)
                        } label: {
                            Label("Delete", systemImage: "trash")
                        }
                    }
                }
            } footer: {
                Text("Kept on this iPhone. Tap a note to open it. Swipe left to delete it, right to file it in a folder.")
            }
        }
        .scrollContentBackground(.hidden)
        .background(Brand.paper.ignoresSafeArea())
        .navigationTitle("All notes")
        .navigationBarTitleDisplayMode(.inline)
        .searchable(text: $query,
                    placement: .navigationBarDrawer(displayMode: .always),
                    prompt: "Search notes")
        .overlay {
            if shown.isEmpty {
                ContentUnavailableView.search(text: query)
            }
        }
        .toolbar {
            ToolbarItemGroup(placement: .topBarTrailing) {
                Menu {
                    Button {
                        importing = true
                    } label: {
                        Label("Import files", systemImage: "square.and.arrow.down")
                    }
                    Button {
                        let files = model.exportAll()
                        if !files.isEmpty {
                            sharing = Shared(items: files)
                        }
                    } label: {
                        Label("Export all notes", systemImage: "square.and.arrow.up.on.square")
                    }
                } label: {
                    Label("More", systemImage: "ellipsis.circle")
                }
                Button {
                    model.newNote(in: folder)
                    dismiss()
                } label: {
                    Label("New note", systemImage: "square.and.pencil")
                }
            }
        }
        .sheet(item: $filing) { target in
            FolderPicker(folders: model.folders, current: target.folder) { name in
                model.move(target.id, to: name)
            }
        }
        .sheet(item: $sharing) { shared in
            ActivityView(items: shared.items)
                .presentationDetents([.medium, .large])
                .ignoresSafeArea()
        }
        .fileImporter(isPresented: $importing,
                      allowedContentTypes: [.plainText],
                      allowsMultipleSelection: true) { result in
            if case .success(let files) = result {
                let count = model.importFiles(files, into: folder)
                if count == 0 {
                    model.problem = "Nothing came in. bolovaat reads text and Markdown files."
                }
            }
        }
        .alert("Title", isPresented: Binding(
            get: { renamingID != nil },
            set: { if !$0 { renamingID = nil } }
        )) {
            TextField("Leave empty to use the first line", text: $newTitle)
            Button("Cancel", role: .cancel) {}
            Button("Save") {
                if let renamingID {
                    model.rename(renamingID, to: newTitle)
                }
            }
        }
        .onChange(of: model.folders) { _, names in
            // The last note left the folder being shown.
            if let folder, !names.contains(folder) {
                self.folder = nil
            }
        }
    }

    private var folderChips: some View {
        ScrollView(.horizontal, showsIndicators: false) {
            HStack(spacing: 8) {
                chip("All", selected: folder == nil) {
                    folder = nil
                }
                ForEach(model.folders, id: \.self) { name in
                    chip(name, selected: folder == name) {
                        folder = name
                    }
                }
            }
            .padding(2)
        }
    }

    private func chip(_ title: String, selected: Bool, action: @escaping () -> Void) -> some View {
        Button(action: action) {
            Text(title)
                .font(.footnote.weight(.semibold))
                .lineLimit(1)
                .foregroundStyle(selected ? Brand.paper : Brand.ink)
                .padding(.horizontal, 14)
                .padding(.vertical, 8)
                .background(selected ? Brand.ink : Brand.card, in: Capsule())
        }
        .buttonStyle(.borderless)
        .accessibilityAddTraits(selected ? .isSelected : [])
    }

    /// A note as a card: its title, the start of it, and when it was changed.
    private func card(_ item: Note) -> some View {
        let isOpen = item.id == model.currentID
        return VStack(alignment: .leading, spacing: 6) {
            Text(item.title.isEmpty ? "New note" : item.title)
                .font(.system(.headline, design: .rounded, weight: .bold))
                .foregroundStyle(Brand.ink)
                .lineLimit(2)
            if !item.preview.isEmpty {
                Text(item.preview)
                    .font(.subheadline)
                    .foregroundStyle(Brand.graphite)
                    .lineLimit(3)
            }
            HStack(spacing: 8) {
                Text(isOpen ? "On the page now" : Self.date(item.modified))
                    .foregroundStyle(isOpen ? Brand.accent : Brand.graphite)
                if let name = item.folder {
                    Label(name, systemImage: "folder")
                        .labelStyle(.titleAndIcon)
                        .lineLimit(1)
                        .padding(.horizontal, 8)
                        .padding(.vertical, 3)
                        .background(Brand.well, in: Capsule())
                        .foregroundStyle(Brand.graphite)
                }
                if item.original != nil {
                    Image(systemName: "sparkles")
                        .foregroundStyle(Brand.accent)
                        .accessibilityLabel("Tidied")
                }
            }
            .font(.footnote)
            .padding(.top, 2)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .padding(16)
        .background(Brand.card, in: RoundedRectangle(cornerRadius: 20, style: .continuous))
        .shadow(color: Brand.shadow.opacity(0.05), radius: 6, y: 2)
        .contentShape(Rectangle())
    }

    /// The time for a note changed today, the day for an older one.
    private static func date(_ when: Date) -> String {
        if Calendar.current.isDateInToday(when) {
            return when.formatted(date: .omitted, time: .shortened)
        }
        return when.formatted(date: .abbreviated, time: .omitted)
    }
}

/// The note as it was before it was tidied, with a way to put it back.
private struct OriginalView: View {
    let text: String
    let restore: () -> Void
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        NavigationStack {
            ScrollView {
                Text(text)
                    .font(.body)
                    .foregroundStyle(Brand.ink)
                    .textSelection(.enabled)
                    .frame(maxWidth: .infinity, alignment: .leading)
                    .padding(20)
            }
            .background(Brand.paper.ignoresSafeArea())
            .navigationTitle("What you said")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Done") {
                        dismiss()
                    }
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Put it back") {
                        restore()
                        dismiss()
                    }
                }
            }
        }
        .presentationDetents([.medium, .large])
    }
}

/// The to-dos found in a note. Untick any that are wrong, then add the rest.
private struct FoundTasksView: View {
    let found: [String]
    let add: ([String]) -> Void
    @Environment(\.dismiss) private var dismiss
    @State private var skipped: Set<Int> = []

    private var chosen: [String] {
        found.indices.filter { !skipped.contains($0) }.map { found[$0] }
    }

    var body: some View {
        NavigationStack {
            List {
                Section {
                    ForEach(found.indices, id: \.self) { index in
                        Button {
                            if skipped.contains(index) {
                                skipped.remove(index)
                            } else {
                                skipped.insert(index)
                            }
                        } label: {
                            HStack(spacing: 14) {
                                Image(systemName: skipped.contains(index) ? "circle" : "checkmark.circle.fill")
                                    .font(.system(size: 24, weight: .light))
                                    .foregroundStyle(skipped.contains(index) ? Brand.faint : Brand.accent)
                                Text(found[index])
                                    .foregroundStyle(Brand.ink)
                                    .frame(maxWidth: .infinity, alignment: .leading)
                            }
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.plain)
                    }
                } footer: {
                    Text("Found in this note, on this iPhone. They go to the Tasks tab, and to the reader when it is connected.")
                }
                .listRowBackground(Brand.card)
            }
            .scrollContentBackground(.hidden)
            .background(Brand.paper.ignoresSafeArea())
            .navigationTitle("Tasks in this note")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Cancel") {
                        dismiss()
                    }
                }
                ToolbarItem(placement: .confirmationAction) {
                    Button(chosen.count == 1 ? "Add 1" : "Add \(chosen.count)") {
                        add(chosen)
                        dismiss()
                    }
                    .disabled(chosen.isEmpty)
                }
            }
        }
        .presentationDetents([.medium, .large])
    }
}

/// Choosing a folder for a note: one already in use, a new one, or none.
private struct FolderPicker: View {
    let folders: [String]
    let current: String?
    let choose: (String?) -> Void
    @Environment(\.dismiss) private var dismiss
    @State private var name = ""

    private var trimmed: String {
        name.trimmingCharacters(in: .whitespacesAndNewlines)
    }

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    option("No folder", symbol: "tray", selected: current == nil) {
                        pick(nil)
                    }
                    ForEach(folders, id: \.self) { folder in
                        option(folder, symbol: "folder", selected: current == folder) {
                            pick(folder)
                        }
                    }
                }
                Section {
                    HStack {
                        TextField("Name", text: $name)
                            .submitLabel(.done)
                            .onSubmit {
                                if !trimmed.isEmpty {
                                    pick(trimmed)
                                }
                            }
                        Button("Add") {
                            pick(trimmed)
                        }
                        .disabled(trimmed.isEmpty)
                    }
                } header: {
                    Text("New folder")
                } footer: {
                    Text("A folder stays for as long as a note is in it.")
                }
            }
            .scrollContentBackground(.hidden)
            .background(Brand.paper.ignoresSafeArea())
            .navigationTitle("Folder")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .cancellationAction) {
                    Button("Cancel") {
                        dismiss()
                    }
                }
            }
        }
        .presentationDetents([.medium, .large])
    }

    private func option(_ title: String, symbol: String, selected: Bool,
                        action: @escaping () -> Void) -> some View {
        Button(action: action) {
            HStack {
                Label(title, systemImage: symbol)
                    .foregroundStyle(Brand.ink)
                Spacer()
                if selected {
                    Image(systemName: "checkmark")
                        .foregroundStyle(Brand.accent)
                }
            }
        }
    }

    private func pick(_ folder: String?) {
        choose(folder)
        dismiss()
    }
}

// MARK: - Tasks

/// The task list. It is the same list as the reader's Tasks screen: ticking a
/// task there ticks it here, and the other way round.
struct TasksView: View {
    @ObservedObject var model: NoteModel
    @State private var draft = ""
    @State private var editingID: UUID?
    @State private var newTitle = ""
    @State private var confirmClear = false
    @State private var showReader = false
    @FocusState private var adding: Bool

    private var isFull: Bool {
        model.tasks.count >= ReaderClient.maxTasks
    }

    private var doneCount: Int {
        model.tasks.filter { $0.d }.count
    }

    /// The line under the title.
    private var summary: String {
        if model.tasks.isEmpty {
            return "Add your first task below"
        }
        if doneCount == model.tasks.count { return "All done" }
        return "\(doneCount) of \(model.tasks.count) completed"
    }

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                header
                    .padding(.horizontal, 20)
                List {
                    Section {
                        addRow
                        ForEach(model.tasks) { task in
                            row(task)
                        }
                        .onDelete { offsets in
                            model.tasks.remove(atOffsets: offsets)
                        }
                    } footer: {
                        syncNote
                    }
                    .listRowBackground(Brand.card)
                }
                .listStyle(.insetGrouped)
                .contentMargins(.top, 20, for: .scrollContent)
                .contentMargins(.horizontal, 20, for: .scrollContent)
                .scrollContentBackground(.hidden)
                // Dragging the list puts the keyboard away.
                .scrollDismissesKeyboard(.immediately)
            }
            .padding(.top, 8)
            .background(Brand.paper.ignoresSafeArea())
            .toolbar(.hidden, for: .navigationBar)
            .toolbar {
                // Always a way to put the keyboard away and get the tab bar back.
                ToolbarItemGroup(placement: .keyboard) {
                    Spacer()
                    Button("Done") {
                        finishAdding()
                    }
                }
            }
            .navigationDestination(isPresented: $showReader) {
                ReaderSetupView(model: model)
            }
            .sensoryFeedback(.selection, trigger: doneCount)
            .alert("Edit task", isPresented: Binding(
                get: { editingID != nil },
                set: { if !$0 { editingID = nil } }
            )) {
                TextField("Task", text: $newTitle)
                Button("Cancel", role: .cancel) {}
                Button("Save") {
                    if let editingID { model.renameTask(editingID, to: newTitle) }
                }
                .disabled(newTitle.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
            }
            .confirmationDialog("Clear completed tasks?", isPresented: $confirmClear,
                                titleVisibility: .visible) {
                Button("Clear completed", role: .destructive) {
                    withAnimation { model.clearFinishedTasks() }
                }
            }
        }
    }

    // MARK: Header

    private var header: some View {
        VStack(alignment: .leading, spacing: 14) {
            VStack(alignment: .leading, spacing: 6) {
                HStack(alignment: .center) {
                    Bead(tone: .sage, size: 19)
                    Text("Tasks")
                        .font(.system(size: 34, weight: .bold, design: .rounded))
                        .accessibilityAddTraits(.isHeader)
                        .foregroundStyle(Brand.ink)
                    Spacer()
                    readerChip
                }
                HStack(alignment: .firstTextBaseline) {
                    Text(summary)
                        .font(.callout)
                        .foregroundStyle(Brand.graphite)
                    Spacer()
                    if doneCount > 0 {
                        Button("Clear completed") {
                            confirmClear = true
                        }
                        .font(.footnote.weight(.semibold))
                    }
                }
            }
            if !model.tasks.isEmpty {
                progressBar
            }
        }
        .padding(.top, 8)
        .dynamicTypeSize(...DynamicTypeSize.xxxLarge)
    }

    /// The reader, in two words. Opens the reader screen.
    private var readerChip: some View {
        Button {
            adding = false
            showReader = true
        } label: {
            HStack(spacing: 8) {
                Bead(tone: chipTone, size: 11)
                Text(chipTitle)
                    .font(.subheadline.weight(.semibold))
                    .foregroundStyle(Brand.ink)
            }
            .padding(.horizontal, 14)
            .padding(.vertical, 9)
            .background(Brand.card, in: Capsule())
            .shadow(color: Brand.shadow.opacity(0.16), radius: 8, x: 0, y: 2)
        }
        .buttonStyle(.plain)
        .accessibilityLabel(model.isConnected ? "Reader connected" : chipTitle)
        .accessibilityHint("Opens the reader screen")
    }

    private var chipTitle: String {
        if model.isConnected {
            return "X4 Pro"
        }
        return model.hasSeenReader ? "Offline" : "Add reader"
    }

    private var chipTone: BeadTone {
        switch model.link {
        case .connected: return .sage
        case .offline: return model.hasSeenReader ? .amber : .stone
        case .checking: return .stone
        }
    }

    private var progressBar: some View {
        GeometryReader { geometry in
            let share = CGFloat(doneCount) / CGFloat(max(1, model.tasks.count))
            ZStack(alignment: .leading) {
                Capsule()
                    .fill(Brand.well)
                Capsule()
                    .fill(Brand.accent)
                    .frame(width: doneCount == 0 ? 0 : max(10, geometry.size.width * share))
            }
        }
        .frame(height: 7)
        .animation(.easeOut(duration: 0.3), value: doneCount)
        .animation(.easeOut(duration: 0.3), value: model.tasks.count)
        .accessibilityElement()
        .accessibilityLabel(summary)
    }

    // MARK: Rows

    private func row(_ task: ReaderTask) -> some View {
        Button {
            withAnimation(.easeOut(duration: 0.2)) {
                model.toggleTask(task.id)
            }
        } label: {
            HStack(spacing: 16) {
                Image(systemName: task.d ? "checkmark.circle.fill" : "circle")
                    .font(.system(size: 26, weight: .light))
                    .foregroundStyle(task.d ? Brand.accent : Brand.faint)
                Text(task.t)
                    .strikethrough(task.d)
                    .foregroundStyle(task.d ? Brand.graphite : Brand.ink)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
            .frame(minHeight: 46)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(task.t)
        .accessibilityValue(task.d ? "Completed" : "To do")
        .swipeActions(edge: .leading) {
            Button {
                adding = false
                newTitle = task.t
                editingID = task.id
            } label: {
                Label("Edit", systemImage: "pencil")
            }
            .tint(Brand.accent)
        }
        // Once a row has any swipe action of its own, SwiftUI stops adding
        // the Delete that onDelete supplies, so the row brings its own.
        .swipeActions(edge: .trailing) {
            Button(role: .destructive) {
                model.tasks.removeAll { $0.id == task.id }
            } label: {
                Label("Delete", systemImage: "trash")
            }
        }
    }

    private var addRow: some View {
        HStack(spacing: 16) {
            Button {
                if draft.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty {
                    adding = true
                } else {
                    submitDraft()
                }
            } label: {
                Image(systemName: draft.isEmpty ? "plus.circle" : "plus.circle.fill")
                    .font(.system(size: 26, weight: .light))
                    .frame(width: 44, height: 44)
                    .contentShape(Rectangle())
            }
            .buttonStyle(.borderless)
            .disabled(isFull)
            .accessibilityLabel("Add task")
            .padding(.horizontal, -9)
            TextField(isFull ? "The list is full (40 tasks)" : "Add a task\u{2026}", text: $draft)
                .foregroundStyle(Brand.ink)
                .focused($adding)
                .submitLabel(.return)
                .onSubmit {
                    submitDraft()
                }
                .disabled(isFull)
        }
        .frame(minHeight: 46)
    }

    // MARK: Under the list

    /// Where the list lives, and how fresh it is.
    private var syncNote: some View {
        VStack(spacing: 4) {
            Label(syncTitle, systemImage: syncSymbol)
                .font(.subheadline)
                .foregroundStyle(Brand.graphite)
            TimelineView(.periodic(from: .now, by: 20)) { context in
                Text(syncDetail(now: context.date))
                    .font(.footnote)
                    .foregroundStyle(Brand.graphite)
                    .multilineTextAlignment(.center)
            }
        }
        .frame(maxWidth: .infinity)
        .padding(.top, 18)
        .textCase(nil)
    }

    private var syncTitle: String {
        if model.isConnected {
            if model.taskSyncFailed { return "Couldn’t sync tasks" }
            if model.tasksUnsent || model.tasksSyncedAt == nil { return "Syncing tasks…" }
            return "Synced with your reader"
        }
        return model.hasSeenReader ? "Can't reach your reader" : "Kept on this iPhone"
    }

    private var syncSymbol: String {
        if model.isConnected {
            return model.taskSyncFailed ? "exclamationmark.circle" : "arrow.triangle.2.circlepath"
        }
        return model.hasSeenReader ? "wifi.slash" : "iphone"
    }

    private func syncDetail(now: Date) -> String {
        guard model.isConnected else {
            return model.hasSeenReader
                ? "Changes are kept here and sent when it is back."
                : "Connect a reader and the list shows on its screen too."
        }
        if model.taskSyncFailed { return "Your tasks are on this iPhone. Retrying automatically." }
        if model.tasksUnsent { return "Sending your changes to the reader." }
        guard let when = model.tasksSyncedAt else {
            return "Checking the list\u{2026}"
        }
        let minutes = Int(now.timeIntervalSince(when) / 60)
        if minutes < 1 {
            return "Last updated just now"
        }
        return "Last updated \(minutes) min ago"
    }

    // MARK: Keyboard

    /// Return adds the task and keeps the keyboard up for the next one.
    /// Return on an empty line puts the keyboard away.
    private func submitDraft(keepKeyboard: Bool = true) {
        guard !isFull else { return }
        let text = draft.trimmingCharacters(in: .whitespacesAndNewlines)
        draft = ""
        guard !text.isEmpty else {
            adding = false
            return
        }
        withAnimation {
            model.addTask(text)
        }
        adding = keepKeyboard && !isFull
    }

    /// Done keeps whatever was typed as a task, then puts the keyboard away.
    private func finishAdding() {
        if adding { submitDraft(keepKeyboard: false) }
        adding = false
        hideKeyboard()
    }
}

// MARK: - Microphone

/// Only this control and the waveform observe the audio stream. The rest of
/// the page doesn't need to lay out again for each microphone buffer.
private struct MicrophoneButton: View {
    @ObservedObject var meter: LevelMeter
    let state: Dictation.State
    let download: Double?
    let action: () -> Void
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var phase

    private var listening: Bool { state == .listening }
    private var level: CGFloat {
        guard listening, !reduceMotion else { return 0 }
        // Hold the peak for about a tenth of a second between audio buffers.
        return WaveformView.height(meter.levels.suffix(3).max() ?? 0)
    }

    var body: some View {
        Button(action: action) {
            ZStack {
                if state == .idle && !reduceMotion && phase == .active {
                    Circle()
                        .fill(BeadTone.clay.base.opacity(0.22))
                        .phaseAnimator([false, true]) { halo, expanded in
                            halo.scaleEffect(expanded ? 1.27 : 1.11)
                                .opacity(expanded ? 0.38 : 1)
                        } animation: { _ in .easeInOut(duration: 2.1) }
                }
                if listening {
                    Circle()
                        .fill(Brand.accent.opacity(0.14))
                        .scaleEffect(1.13 + 0.23 * level)
                    Circle()
                        .stroke(Brand.accent.opacity(0.36), lineWidth: 1.5)
                        .scaleEffect(1.10 + 0.14 * level)
                }
                Bead(tone: listening ? .recording : .mic, size: 88)
                    .scaleEffect(1 + 0.055 * level)
                symbol
            }
            .frame(width: 88, height: 88)
            .contentShape(Circle())
            .animation(reduceMotion ? nil : .smooth(duration: 0.16), value: level)
        }
        .buttonStyle(MicPressStyle())
        .disabled(state == .stopping)
        .accessibilityLabel(label)
        .sensoryFeedback(.impact(weight: .medium), trigger: state) { _, new in
            new == .preparing || new == .stopping
        }
    }

    @ViewBuilder private var symbol: some View {
        switch state {
        case .idle, .listening:
            Image(systemName: listening ? "stop.fill" : "mic.fill")
                .font(.system(size: listening ? 29 : 34, weight: .semibold))
                .foregroundStyle(.white)
                .contentTransition(.symbolEffect(.replace))
        case .preparing:
            if let download {
                Circle()
                    .stroke(.white.opacity(0.3), lineWidth: 3)
                    .overlay {
                        Circle()
                            .trim(from: 0, to: min(1, max(0, download)))
                            .stroke(.white, style: StrokeStyle(lineWidth: 3, lineCap: .round))
                            .rotationEffect(.degrees(-90))
                    }
                    .padding(8)
                Image(systemName: "xmark")
                    .font(.title3.bold())
                    .foregroundStyle(.white)
            } else {
                ProgressView().tint(.white)
            }
        case .stopping:
            ProgressView().tint(.white)
        }
    }

    private var label: String {
        switch state {
        case .idle: return "Start listening"
        case .preparing: return "Cancel"
        case .listening: return "Stop listening"
        case .stopping: return "Finishing"
        }
    }
}

private struct MicPressStyle: ButtonStyle {
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    func makeBody(configuration: Configuration) -> some View {
        configuration.label
            .scaleEffect(configuration.isPressed && !reduceMotion ? 0.92 : 1)
            .brightness(configuration.isPressed ? -0.06 : 0)
            .animation(reduceMotion ? nil : .spring(duration: 0.24, bounce: 0.32),
                       value: configuration.isPressed)
    }
}

// MARK: - Timer

/// The reader's timer, run from the phone. It counts down on the reader's
/// screen; this tab starts it, pauses it and shows the same time.
struct TimerView: View {
    @ObservedObject var model: NoteModel
    @State private var minutes = 25

    private static let presets = [5, 10, 15, 25, 45, 60]

    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    HStack(spacing: 10) {
                        Bead(tone: .amber, size: 19)
                        Text("Timer")
                            .font(.system(size: 34, weight: .bold, design: .rounded))
                            .foregroundStyle(Brand.ink)
                            .accessibilityAddTraits(.isHeader)
                    }
                    face
                    buttons
                    Text(model.isConnected
                         ? "The timer runs on the reader and shows on its screen. This tab follows it."
                         : "The timer runs on the reader. Connect the reader to use it.")
                        .font(.footnote)
                        .foregroundStyle(Brand.graphite)
                }
                .padding(.horizontal, 20)
                .padding(.top, 16)
            }
            .background(Brand.paper.ignoresSafeArea())
            .toolbar(.hidden, for: .navigationBar)
        }
    }

    /// The time, large, on a card.
    private var face: some View {
        VStack(spacing: 14) {
            Group {
                switch model.timerState {
                case .none:
                    Text("\(minutes):00")
                case .running(let ends):
                    Text(ends, style: .timer)
                case .paused(let remaining):
                    Text(Self.clock(remaining))
                        .foregroundStyle(Brand.graphite)
                case .finished:
                    Text("Time's up")
                }
            }
            .font(.system(size: 64, weight: .bold, design: .rounded))
            .monospacedDigit()
            .minimumScaleFactor(0.5)
            .lineLimit(1)
            .foregroundStyle(Brand.ink)
            .frame(maxWidth: .infinity)

            if model.timerState == .none {
                HStack(spacing: 8) {
                    ForEach(Self.presets, id: \.self) { value in
                        Button {
                            minutes = value
                        } label: {
                            Text("\(value)")
                                .font(.footnote.weight(.semibold))
                                .foregroundStyle(minutes == value ? Brand.paper : Brand.ink)
                                .frame(maxWidth: .infinity, minHeight: 36)
                                .background(minutes == value ? Brand.ink : Brand.well, in: Capsule())
                        }
                        .buttonStyle(.plain)
                        .accessibilityLabel("\(value) minutes")
                    }
                }
                Stepper("\(minutes) min", value: $minutes, in: 1...180)
                    .font(.subheadline)
                    .foregroundStyle(Brand.graphite)
            }
        }
        .padding(22)
        .background(Brand.card, in: RoundedRectangle(cornerRadius: 26, style: .continuous))
    }

    @ViewBuilder
    private var buttons: some View {
        HStack(spacing: 10) {
            switch model.timerState {
            case .none:
                action("Start", symbol: "play.fill", strong: true) {
                    model.timer("start", seconds: minutes * 60)
                }
            case .running:
                action("Pause", symbol: "pause.fill", strong: true) {
                    model.timer("pause")
                }
                action("+1 min", symbol: "plus") {
                    model.timer("add", seconds: 60)
                }
                action("Cancel", symbol: "xmark") {
                    model.timer("cancel")
                }
            case .paused:
                action("Resume", symbol: "play.fill", strong: true) {
                    model.timer("resume")
                }
                action("Cancel", symbol: "xmark") {
                    model.timer("cancel")
                }
            case .finished:
                action("Done", symbol: "checkmark", strong: true) {
                    model.timer("cancel")
                }
            }
        }
        .disabled(!model.isConnected)
        .opacity(model.isConnected ? 1 : 0.5)
    }

    private func action(_ title: String, symbol: String, strong: Bool = false,
                        run: @escaping () -> Void) -> some View {
        Button(action: run) {
            Label(title, systemImage: symbol)
                .font(.subheadline.weight(.semibold))
                .foregroundStyle(strong ? Brand.paper : Brand.ink)
                .frame(maxWidth: .infinity, minHeight: 48)
                .background(strong ? Brand.ink : Brand.card, in: Capsule())
        }
        .buttonStyle(.plain)
    }

    private static func clock(_ seconds: TimeInterval) -> String {
        let whole = Int(seconds.rounded())
        return String(format: "%d:%02d", whole / 60, whole % 60)
    }
}

// MARK: - Draw

/// The reader's drawing. Draw here with a finger and the stroke goes onto the
/// reader's page; strokes made on the reader show here too. Undo and Clear
/// work on the reader's page. A reader on older firmware can't take strokes
/// from the phone, and then this tab only shows the drawing.
struct DrawView: View {
    @ObservedObject var model: NoteModel
    @State private var confirmClear = false
    /// The stroke under the finger, in this view's points.
    @State private var live: [CGPoint] = []
    /// Strokes on their way to the reader, in the reader's pixels.
    @State private var sent: [[CGPoint]] = []

    private var canDraw: Bool {
        model.isConnected && model.readerTakesStrokes
    }

    private var hint: String {
        if !model.isConnected {
            return "The drawing lives on the reader. Connect the reader to see it."
        }
        if canDraw {
            return "Draw here with a finger and it shows on the reader. What you draw on the reader shows here."
        }
        return "Draw on the reader with a stylus or a finger, and the page shows here. To draw from the phone, update the reader's software from the installer page."
    }

    var body: some View {
        NavigationStack {
            VStack(alignment: .leading, spacing: 16) {
                HStack(spacing: 10) {
                    Bead(tone: .sage, size: 19)
                    Text("Draw")
                        .font(.system(size: 34, weight: .bold, design: .rounded))
                        .foregroundStyle(Brand.ink)
                        .accessibilityAddTraits(.isHeader)
                }
                page
                HStack(spacing: 10) {
                    tool("Show on reader", symbol: "ipad") {
                        model.sketchCommand("open")
                    }
                    tool("Undo", symbol: "arrow.uturn.backward") {
                        model.sketchCommand("undo")
                    }
                    tool("Clear", symbol: "trash") {
                        confirmClear = true
                    }
                }
                .disabled(!model.isConnected)
                .opacity(model.isConnected ? 1 : 0.5)
                Text(hint)
                    .font(.footnote)
                    .foregroundStyle(Brand.graphite)
                Spacer(minLength: 0)
            }
            .padding(.horizontal, 20)
            .padding(.top, 16)
            .background(Brand.paper.ignoresSafeArea())
            .toolbar(.hidden, for: .navigationBar)
            .confirmationDialog("Clear the drawing on the reader?", isPresented: $confirmClear,
                                titleVisibility: .visible) {
                Button("Clear", role: .destructive) {
                    model.sketchCommand("clear")
                }
            }
        }
        .onAppear {
            model.watchSketch(true)
        }
        .onDisappear {
            model.watchSketch(false)
        }
    }

    /// The reader's page, at its own shape: 800 by 480.
    private var page: some View {
        GeometryReader { geometry in
            // One of the reader's pixels, in this view's points.
            let scale = geometry.size.width / 800
            ZStack {
                Color.white
                if let image = model.sketch {
                    Image(uiImage: image)
                        .resizable()
                        .frame(width: geometry.size.width, height: geometry.size.height)
                        .accessibilityLabel("The drawing on the reader")
                } else {
                    Text(model.isConnected ? "Fetching the drawing…" : "No reader")
                        .font(.subheadline)
                        .foregroundStyle(Color.gray)
                }
                // Ink the reader hasn't shown back yet, and the stroke being made.
                Path { path in
                    for stroke in sent {
                        add(stroke.map { CGPoint(x: $0.x * scale, y: $0.y * scale) }, to: &path)
                    }
                    add(live, to: &path)
                }
                .stroke(Color.black,
                        style: StrokeStyle(lineWidth: max(1.5, 5 * scale), lineCap: .round, lineJoin: .round))
            }
            .frame(width: geometry.size.width, height: geometry.size.height)
            .clipShape(RoundedRectangle(cornerRadius: 18, style: .continuous))
            .contentShape(Rectangle())
            .gesture(
                DragGesture(minimumDistance: 0)
                    .onChanged { value in
                        guard canDraw else { return }
                        if let last = live.last,
                           hypot(value.location.x - last.x, value.location.y - last.y) < 1.5 {
                            return
                        }
                        live.append(value.location)
                    }
                    .onEnded { _ in
                        let stroke = live.map { CGPoint(x: $0.x / scale, y: $0.y / scale) }
                        live = []
                        guard canDraw, !stroke.isEmpty else { return }
                        sent.append(stroke)
                        model.draw(stroke)
                    }
            )
        }
        .aspectRatio(800.0 / 480.0, contentMode: .fit)
        .shadow(color: Brand.shadow.opacity(0.06), radius: 8, y: 3)
        .onChange(of: model.sketchVersion) { _, _ in
            // The reader's page has come back with everything that was sent.
            if model.strokesInFlight == 0 {
                sent = []
            }
        }
    }

    private func add(_ points: [CGPoint], to path: inout Path) {
        guard let first = points.first else { return }
        path.move(to: first)
        if points.count == 1 {
            path.addLine(to: first)     // a tap leaves a dot
        }
        for point in points.dropFirst() {
            path.addLine(to: point)
        }
    }

    private func tool(_ title: String, symbol: String, run: @escaping () -> Void) -> some View {
        Button(action: run) {
            Label(title, systemImage: symbol)
                .font(.footnote.weight(.semibold))
                .foregroundStyle(Brand.ink)
                .frame(maxWidth: .infinity, minHeight: 44)
                .background(Brand.card, in: Capsule())
        }
        .buttonStyle(.plain)
    }
}

// MARK: - Waveform

/// The last few seconds of microphone loudness, newest on the right, drawn
/// like the voice in the drawing on bolovaat.com: a rod for each moment with a
/// small bead at each end and a bigger one in the middle.
private struct WaveformView: View {
    @ObservedObject var meter: LevelMeter

    private static let rods = 28
    /// The colours repeat along the row.
    private static let tones: [BeadTone] = [.ivory, .clay, .ivory, .sage, .clay, .ivory, .sage]

    var body: some View {
        Canvas { context, size in
            let levels = meter.levels
            let perRod = max(1, levels.count / WaveformView.rods)
            let step = size.width / CGFloat(WaveformView.rods)
            let middle = size.height / 2
            var lifted = context
            lifted.addFilter(.shadow(color: Brand.shadow.opacity(0.3), radius: 1.5, x: 0, y: 1.5))

            for rod in 0..<WaveformView.rods {
                // A rod stands for a few readings and shows the loudest.
                var peak: Float = 0
                let first = rod * perRod
                let end = min(levels.count, first + perRod)
                if first < end {
                    for index in first..<end {
                        peak = max(peak, levels[index])
                    }
                }
                let share = WaveformView.height(peak)
                let x = step * (CGFloat(rod) + 0.5)
                let reach = share * (middle - 4)
                let tone = WaveformView.tones[rod % WaveformView.tones.count]
                if reach > 4 {
                    var line = Path()
                    line.move(to: CGPoint(x: x, y: middle - reach))
                    line.addLine(to: CGPoint(x: x, y: middle + reach))
                    context.stroke(line, with: .color(tone.deep.opacity(0.6)), lineWidth: 1.5)
                    WaveformView.bead(lifted, at: CGPoint(x: x, y: middle - reach), radius: 2.6, tone: .ivory)
                    WaveformView.bead(lifted, at: CGPoint(x: x, y: middle + reach), radius: 2.6, tone: .ivory)
                }
                WaveformView.bead(lifted, at: CGPoint(x: x, y: middle), radius: 2.4 + share * 3.6, tone: tone)
            }
        }
        .accessibilityHidden(true)
    }

    private static func bead(_ context: GraphicsContext, at centre: CGPoint, radius: CGFloat, tone: BeadTone) {
        let box = CGRect(x: centre.x - radius, y: centre.y - radius, width: radius * 2, height: radius * 2)
        context.fill(Path(ellipseIn: box),
                     with: .radialGradient(Gradient(colors: [tone.light, tone.base, tone.deep]),
                                           center: CGPoint(x: centre.x - radius * 0.3, y: centre.y - radius * 0.35),
                                           startRadius: 0,
                                           endRadius: radius * 1.5))
    }

    /// Loudness on a decibel scale, so quiet speech still shows: -50 dB is
    /// flat and -8 dB fills the height.
    static func height(_ rms: Float) -> CGFloat {
        guard rms > 0 else { return 0 }
        let decibels = 20 * log10(rms)
        let share = (decibels + 50) / 42
        return CGFloat(min(1, max(0, share)))
    }
}

// MARK: - Settings

struct SettingsView: View {
    @ObservedObject var model: NoteModel
    @Environment(\.dismiss) private var dismiss
    @State private var confirmClear = false
    @State private var confirmReplace = false

    private static let privacyURL = URL(string: "https://bolovaat.com/privacy.html")!
    private static let supportURL = URL(string: "https://bolovaat.com/support.html")!
    private static let version = Bundle.main.infoDictionary?["CFBundleShortVersionString"] as? String ?? ""

    private var wordsDetail: String {
        switch model.corrections.count {
        case 0: return "None yet"
        case 1: return "1 fix"
        default: return "\(model.corrections.count) fixes"
        }
    }

    var body: some View {
        Form {
            Section {
                NavigationLink {
                    ReaderSetupView(model: model)
                } label: {
                    readerRow
                }
            } header: {
                Text("Reader")
            } footer: {
                Text("bolovaat can show your note on an Xteink X4 Pro reader running the X4 Pro Terminal firmware, on the same Wi-Fi as this iPhone.")
            }

            Section {
                NavigationLink {
                    WordsView(model: model)
                } label: {
                    LabeledContent {
                        Text(wordsDetail)
                    } label: {
                        Label("Names and words", systemImage: "textformat.abc")
                            .foregroundStyle(Brand.ink)
                    }
                }
            } header: {
                Text("Dictation")
            } footer: {
                Text("Teach bolovaat the names and words it gets wrong.")
            }

            Section {
                Button {
                    confirmReplace = true
                } label: {
                    Label("Replace with reader note", systemImage: "arrow.left.arrow.right")
                        .foregroundStyle(model.isConnected ? Brand.ink : Brand.graphite)
                }
                .disabled(!model.isConnected)
                Button(role: .destructive) {
                    confirmClear = true
                } label: {
                    Label("Clear note", systemImage: "trash")
                        .foregroundStyle(.red)
                }
            } header: {
                Text("Note")
            } footer: {
                Text("These act on the note that is open. Clearing empties it here and on the reader; your other notes stay.")
            }

            Section {
                Link(destination: Self.privacyURL) {
                    LinkRow(title: "Privacy policy", symbol: "doc.text")
                }
                Link(destination: Self.supportURL) {
                    LinkRow(title: "Help and support", symbol: "questionmark.circle")
                }
                LabeledContent {
                    Text(Self.version)
                } label: {
                    Label("Version", systemImage: "info.circle")
                        .foregroundStyle(Brand.ink)
                }
            } header: {
                Text("About")
            } footer: {
                Text("bolovaat doesn't collect your data. Speech is turned into text on this iPhone.")
            }
        }
        .scrollContentBackground(.hidden)
        .background(Brand.paper.ignoresSafeArea())
        .navigationTitle("Settings")
        .navigationBarTitleDisplayMode(.inline)
        .confirmationDialog("Replace the open note with what the reader is showing?",
                            isPresented: $confirmReplace, titleVisibility: .visible) {
            Button("Replace note", role: .destructive) {
                Task {
                    await model.loadFromReader()
                    dismiss()
                }
            }
        }
        .confirmationDialog("Empty the open note, here and on the reader?",
                            isPresented: $confirmClear,
                            titleVisibility: .visible) {
            Button("Clear", role: .destructive) {
                model.clear()
                dismiss()
            }
        }
    }

    /// The reader in one row: its address, and how the link is doing.
    private var readerRow: some View {
        HStack(spacing: 14) {
            Image(systemName: "ipad")
                .font(.system(size: 22, weight: .regular))
                .foregroundStyle(Brand.ink)
                .frame(width: 48, height: 48)
                .background(Brand.well,
                            in: RoundedRectangle(cornerRadius: 14, style: .continuous))
            VStack(alignment: .leading, spacing: 3) {
                Text(model.host)
                    .font(.body.weight(.semibold))
                HStack(spacing: 6) {
                    Bead(tone: readerTone, size: 11)
                    Text(readerLine)
                        .font(.subheadline)
                        .foregroundStyle(Brand.graphite)
                }
            }
        }
        .padding(.vertical, 4)
    }

    private var readerTone: BeadTone {
        switch model.link {
        case .checking: return .stone
        case .offline: return model.hasSeenReader ? .amber : .stone
        case .connected: return .sage
        }
    }

    private var readerLine: String {
        switch model.link {
        case .checking:
            return "Looking for it"
        case .offline:
            return model.hasSeenReader ? "Not connected" : "Not set up"
        case .connected(let battery):
            if let battery {
                return "Connected · \(battery)%"
            }
            return "Connected"
        }
    }
}

/// A row that opens a web page: icon, title, and a chevron.
private struct LinkRow: View {
    let title: String
    let symbol: String

    var body: some View {
        HStack {
            Label(title, systemImage: symbol)
                .foregroundStyle(Brand.ink)
            Spacer()
            Image(systemName: "chevron.right")
                .font(.footnote.weight(.semibold))
                .foregroundStyle(Brand.faint)
        }
    }
}

// MARK: - Reader

/// Finds the reader, says how the link is doing, and walks through setting up
/// a new one.
struct ReaderSetupView: View {
    @ObservedObject var model: NoteModel
    @Environment(\.openURL) private var openURL
    @State private var address = ""

    private static let installerURL = URL(string: "https://harshilshahxyz.github.io/xteink-terminal/")!

    private enum Stage {
        case connected, searching, checking, notFound, noWiFi, offline, fresh
    }

    private var stage: Stage {
        if model.isConnected {
            return .connected
        }
        switch model.search {
        case .running: return .searching
        case .notFound: return .notFound
        case .noWiFi: return .noWiFi
        case .found, .idle: break
        }
        if case .checking = model.link {
            return .checking
        }
        return model.hasSeenReader ? .offline : .fresh
    }

    var body: some View {
        Form {
            Section {
                statusCard
            }
            if stage == .connected {
                connectedSection
            } else {
                findSection
                checksSection
                newReaderSection
            }
            addressSection
        }
        .scrollDismissesKeyboard(.immediately)
        .scrollContentBackground(.hidden)
        .background(Brand.paper.ignoresSafeArea())
        .navigationTitle("E-ink reader")
        .navigationBarTitleDisplayMode(.inline)
        .onAppear {
            address = model.host
            // The first time, look without being asked.
            if !model.isConnected && !model.hasSeenReader && model.search == .idle {
                model.findReader()
            }
        }
        .onDisappear {
            model.stopSearch()
        }
    }

    // MARK: Status

    private var statusCard: some View {
        HStack(alignment: .top, spacing: 14) {
            ZStack {
                Circle()
                    .fill(statusTint.opacity(0.16))
                    .frame(width: 44, height: 44)
                if stage == .searching || stage == .checking {
                    ProgressView()
                } else {
                    Image(systemName: statusSymbol)
                        .font(.system(size: 19, weight: .semibold))
                        .foregroundStyle(statusTint)
                }
            }
            VStack(alignment: .leading, spacing: 4) {
                Text(statusTitle)
                    .font(.headline)
                Text(statusDetail)
                    .font(.subheadline)
                    .foregroundStyle(Brand.graphite)
                    .fixedSize(horizontal: false, vertical: true)
                if case .running(let fraction) = model.search {
                    ProgressView(value: fraction)
                        .padding(.top, 4)
                }
            }
        }
        .padding(.vertical, 4)
    }

    private var statusTint: Color {
        switch stage {
        case .connected: return BeadTone.sage.deep
        case .notFound, .noWiFi, .offline: return BeadTone.amber.deep
        case .searching, .checking, .fresh: return Brand.faint
        }
    }

    private var statusSymbol: String {
        switch stage {
        case .connected: return "checkmark"
        case .notFound: return "questionmark"
        case .noWiFi: return "wifi.slash"
        case .offline: return "wifi.exclamationmark"
        case .searching, .checking, .fresh: return "wifi"
        }
    }

    private var statusTitle: String {
        switch stage {
        case .connected: return "Reader connected"
        case .searching: return "Looking for your reader"
        case .checking: return "Checking \(model.host)"
        case .notFound: return "No reader answered"
        case .noWiFi: return "This iPhone isn't on Wi-Fi"
        case .offline: return "Can't reach the reader"
        case .fresh: return "No reader set up"
        }
    }

    private var statusDetail: String {
        switch stage {
        case .connected:
            return "Your note shows on the reader's Notes screen as you talk or type."
        case .searching:
            return "Asking each address on this Wi-Fi. This takes up to 15 seconds."
        case .checking:
            return "One moment."
        case .notFound:
            return "Nothing on this Wi-Fi answered as a reader. Go through the list below, then search again."
        case .noWiFi:
            return "Join the same Wi-Fi as the reader, then search again."
        case .offline:
            return offlineAdvice
        case .fresh:
            return "bolovaat works without one. To show your note on an Xteink X4 Pro, find it below."
        }
    }

    /// What the last failure most likely means, in plain words.
    private var offlineAdvice: String {
        if let code = model.linkFailure {
            switch code {
            case .timedOut:
                return "Nothing answered at \(model.host). The reader may be asleep, or on a different Wi-Fi."
            case .cannotFindHost, .dnsLookupFailed:
                return "The name \(model.host) didn't lead anywhere on this Wi-Fi. Search below to find the reader by its number address."
            case .notConnectedToInternet:
                return "This iPhone isn't on Wi-Fi, or bolovaat isn't allowed to use the local network."
            case .cannotConnectToHost:
                return "Something is at \(model.host), but it didn't answer like a reader."
            default:
                break
            }
        }
        if case .offline(let reason) = model.link {
            return "\(model.host): \(reason)"
        }
        return "Something went wrong reaching \(model.host)."
    }

    // MARK: Connected

    private var signalWords: String? {
        guard let dbm = model.readerSignal else { return nil }
        if dbm >= -60 { return "Strong" }
        if dbm >= -72 { return "Good" }
        return "Weak"
    }

    private var controlPage: URL? {
        URL(string: "http://\(model.readerAddress ?? model.host)/")
    }

    private var connectedSection: some View {
        Section {
            LabeledContent("Address", value: model.readerAddress ?? model.host)
            if case .connected(let battery) = model.link, let battery {
                LabeledContent("Battery", value: "\(battery)%")
            }
            if let signal = signalWords {
                LabeledContent("Wi-Fi signal", value: signal)
            }
            if let page = controlPage {
                Link(destination: page) {
                    Label("Open the reader's control page", systemImage: "safari")
                }
            }
        } footer: {
            Text("The control page has the reader's own settings: text size, the frontlight, tasks and the timer. To move the reader to a different Wi-Fi, use Reset Wi-Fi there.")
        }
    }

    // MARK: Finding

    private var findSection: some View {
        Section {
            if model.isSearching {
                Button("Stop searching") {
                    model.stopSearch()
                }
            } else {
                Button {
                    model.findReader()
                } label: {
                    Label(stage == .fresh ? "Find my reader" : "Search this Wi-Fi again",
                          systemImage: "magnifyingglass")
                }
            }
        } footer: {
            Text("bolovaat asks the addresses on this Wi-Fi which one is a reader. The first time, iOS asks you to allow it to find devices on your local network.")
        }
    }

    private var checksSection: some View {
        Section {
            TipRow(symbol: "power",
                   title: "Wake the reader",
                   detail: "If its screen says Off, press the power button. A reader that is off isn't on Wi-Fi.")
            TipRow(symbol: "wifi",
                   title: "Use the same Wi-Fi",
                   detail: "The reader and this iPhone must be on the same network. Guest networks often keep devices apart.")
            TipRow(symbol: "hand.raised",
                   title: "Allow Local Network",
                   detail: "bolovaat needs it to talk to the reader. Check that it is on in this app's settings.")
            Button("Open bolovaat's settings") {
                if let url = URL(string: UIApplication.openSettingsURLString) {
                    openURL(url)
                }
            }
        } header: {
            Text("If it isn't found")
        }
    }

    private var newReaderSection: some View {
        Section {
            StepRow(number: 1,
                    title: "Install the reader software",
                    detail: "On a computer, open the installer page in Chrome or Edge and plug the X4 Pro in with a USB-C cable. It takes about a minute.")
            ShareLink(item: Self.installerURL) {
                Label("Send the installer link to your computer", systemImage: "square.and.arrow.up")
            }
            StepRow(number: 2,
                    title: "Join the reader to your Wi-Fi",
                    detail: "When it restarts, the reader shows a network called X4-Terminal-Setup. On this iPhone, open Settings, then Wi-Fi, and join it. On the page that opens, pick your home Wi-Fi and type its password.")
            StepRow(number: 3,
                    title: "Come back here",
                    detail: "Put this iPhone back on your home Wi-Fi, then tap Find my reader.")
        } header: {
            Text("Setting up a new reader")
        }
    }

    // MARK: Address

    private var typedAddress: String {
        ReaderClient.normalize(address)
    }

    private var addressSection: some View {
        Section {
            TextField("x4pro.local or 192.168.1.20", text: $address)
                .textInputAutocapitalization(.never)
                .autocorrectionDisabled()
                .keyboardType(.URL)
                .submitLabel(.go)
                .onSubmit {
                    model.useAddress(address)
                }
            Button("Connect to this address") {
                hideKeyboard()
                model.useAddress(address)
            }
            .disabled(typedAddress.isEmpty)
        } header: {
            Text("Or type the address")
        } footer: {
            Text("The reader shows its address on its start screen, and under Menu, then Show address.")
        }
    }
}

private struct StepRow: View {
    let number: Int
    let title: String
    let detail: String

    var body: some View {
        HStack(alignment: .top, spacing: 12) {
            Text("\(number)")
                .font(.footnote.weight(.bold))
                .frame(width: 26, height: 26)
                .background(Brand.accent.opacity(0.18), in: Circle())
            VStack(alignment: .leading, spacing: 3) {
                Text(title)
                    .font(.subheadline.weight(.semibold))
                Text(detail)
                    .font(.footnote)
                    .foregroundStyle(Brand.graphite)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(.vertical, 2)
    }
}

private struct TipRow: View {
    let symbol: String
    let title: String
    let detail: String

    var body: some View {
        HStack(alignment: .top, spacing: 12) {
            Image(systemName: symbol)
                .font(.system(size: 15, weight: .semibold))
                .foregroundStyle(Brand.accent)
                .frame(width: 26, height: 26)
            VStack(alignment: .leading, spacing: 3) {
                Text(title)
                    .font(.subheadline.weight(.semibold))
                Text(detail)
                    .font(.footnote)
                    .foregroundStyle(Brand.graphite)
                    .fixedSize(horizontal: false, vertical: true)
            }
        }
        .padding(.vertical, 2)
    }
}

// MARK: - Names and words

/// Fixes for names and words dictation keeps getting wrong.
struct WordsView: View {
    @ObservedObject var model: NoteModel
    @State private var heard = ""
    @State private var meant = ""

    private var canAdd: Bool {
        !heard.trimmingCharacters(in: .whitespaces).isEmpty
            && !meant.trimmingCharacters(in: .whitespaces).isEmpty
    }

    var body: some View {
        Form {
            Section {
                TextField("Dictation writes, like Nonny", text: $heard)
                    .autocorrectionDisabled()
                TextField("You mean, like Nani", text: $meant)
                    .autocorrectionDisabled()
                Button("Add this fix") {
                    model.addCorrection(heard: heard, meant: meant)
                    heard = ""
                    meant = ""
                }
                .disabled(!canAdd)
            } header: {
                Text("Fix a name or word")
            } footer: {
                Text("Whenever dictation writes the first one, bolovaat puts the second one in your note. Capital letters in the first one don't matter. This changes dictated words only, never what you type.")
            }

            if !model.corrections.isEmpty {
                Section {
                    ForEach(model.corrections) { item in
                        VStack(alignment: .leading, spacing: 2) {
                            Text(item.meant)
                            Text("instead of \(item.heard)")
                                .font(.footnote)
                                .foregroundStyle(Brand.graphite)
                        }
                    }
                    .onDelete { offsets in
                        model.corrections.remove(atOffsets: offsets)
                    }
                } header: {
                    Text("Your fixes")
                } footer: {
                    Text("Swipe a fix to the left to delete it.")
                }
            }
        }
        .scrollDismissesKeyboard(.immediately)
        .scrollContentBackground(.hidden)
        .background(Brand.paper.ignoresSafeArea())
        .navigationTitle("Names and words")
        .navigationBarTitleDisplayMode(.inline)
    }
}

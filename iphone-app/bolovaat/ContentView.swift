import SwiftUI
import UIKit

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

/// The two faces from bolovaat.com, bundled in Fonts/: Afacad Flux for the big
/// titles and JetBrains Mono for small technical lines (an address, a count).
/// Both scale with Dynamic Type. If a face is missing, iOS uses its own font.
private enum Typeface {
    static func display(_ size: CGFloat, relativeTo style: Font.TextStyle = .largeTitle) -> Font {
        .custom("AfacadFlux-Bold", size: size, relativeTo: style)
    }

    static func mono(_ size: CGFloat, relativeTo style: Font.TextStyle = .footnote) -> Font {
        .custom("JetBrainsMono-Regular", size: size, relativeTo: style)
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
    static let mic = BeadTone(0xE8AC92, 0xC47B5B, 0x9A5536)
}

/// A glossy bead, like the ones in the drawing on bolovaat.com. It is lit from
/// the upper left, and shows a window's reflection once it is big enough.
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
            if size >= 40 {
                // The window: two panes, tilted to follow the curve.
                HStack(spacing: size * 0.02) {
                    RoundedRectangle(cornerRadius: size * 0.025, style: .continuous)
                        .frame(width: size * 0.085, height: size * 0.13)
                    RoundedRectangle(cornerRadius: size * 0.025, style: .continuous)
                        .frame(width: size * 0.085, height: size * 0.13)
                }
                .foregroundStyle(Color.white.opacity(0.85))
                .rotationEffect(.degrees(-24))
                .offset(x: -size * 0.2, y: -size * 0.26)
                .blur(radius: size * 0.006)
            } else {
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

struct ContentView: View {
    @StateObject private var model = NoteModel()
    @Environment(\.scenePhase) private var scenePhase
    @FocusState private var editing: Bool
    @State private var showSettings = false
    @State private var showReader = false
    @State private var showAllNotes = false

    var body: some View {
        TabView {
            notesTab
                .tabItem { Label("Notes", systemImage: "note.text") }
            TasksView(model: model)
                .tabItem { Label("Tasks", systemImage: "checklist") }
        }
        .tint(Brand.accent)
        .task {
            await model.run()
        }
        .onChange(of: scenePhase) { _, phase in
            if phase != .active {
                model.pause()
            }
        }
        .onChange(of: model.micState) { _, state in
            // Keep the screen on while listening.
            UIApplication.shared.isIdleTimerDisabled = (state == .listening)
        }
    }

    private var notesTab: some View {
        NavigationStack {
            VStack(spacing: 14) {
                header
                readerCard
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
                SavedNotesView(model: model)
            }
        }
    }

    // MARK: Saved notes bar

    /// The same three controls as the reader's Notes page: All notes, Save and
    /// New note. They need a reader that keeps more than one note.
    private var showsNoteBar: Bool {
        model.isConnected && model.readerKeepsNotes && !editing
            && (!model.note.isEmpty || !model.savedNotes.isEmpty)
    }

    private var noteBar: some View {
        HStack(spacing: 8) {
            if !model.savedNotes.isEmpty {
                Button {
                    showAllNotes = true
                } label: {
                    Label("All notes", systemImage: "chevron.left")
                        .font(.footnote.weight(.semibold))
                        .foregroundStyle(Brand.ink)
                        .padding(.horizontal, 12)
                        .padding(.vertical, 8)
                        .background(Brand.card, in: Capsule())
                }
                .buttonStyle(.plain)
            }
            Spacer(minLength: 4)
            if !model.note.isEmpty {
                if model.noteIsSaved {
                    Label("Saved", systemImage: "checkmark")
                        .font(.footnote.weight(.semibold))
                        .foregroundStyle(Brand.graphite)
                        .padding(.horizontal, 6)
                } else {
                    Button {
                        model.saveNote()
                    } label: {
                        Text("Save")
                            .font(.footnote.weight(.semibold))
                            .foregroundStyle(Brand.ink)
                            .padding(.horizontal, 14)
                            .padding(.vertical, 8)
                            .background(Brand.card, in: Capsule())
                    }
                    .buttonStyle(.plain)
                }
                Button {
                    model.newNote()
                } label: {
                    Label("New note", systemImage: "plus")
                        .font(.footnote.weight(.semibold))
                        .foregroundStyle(Brand.paper)
                        .padding(.horizontal, 12)
                        .padding(.vertical, 8)
                        .background(Brand.ink, in: Capsule())
                }
                .buttonStyle(.plain)
                .disabled(model.micState != .idle)
            }
        }
    }

    // MARK: Header

    private var header: some View {
        HStack(alignment: .top) {
            VStack(alignment: .leading, spacing: 2) {
                HStack(spacing: 10) {
                    Bead(tone: .clay, size: 20)
                    Text("bolovaat")
                        .font(Typeface.display(38))
                        .tracking(-0.4)
                        .foregroundStyle(Brand.ink)
                }
                Text("Your voice, on your reader.")
                    .font(.callout)
                    .foregroundStyle(Brand.graphite)
            }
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
        .padding(.top, 8)
    }

    // MARK: Reader status

    /// The reader is optional. This card says how it is doing in a few words
    /// and opens the reader screen, which does the finding and the fixing.
    private var readerCard: some View {
        Button {
            editing = false
            showReader = true
        } label: {
            HStack(spacing: 14) {
                Bead(tone: statusTone, size: 13)
                VStack(alignment: .leading, spacing: 2) {
                    Text(statusTitle)
                        .font(.subheadline.weight(.semibold))
                        .foregroundStyle(Brand.ink)
                    Text(statusDetail)
                        .font(Typeface.mono(12))
                        .foregroundStyle(Brand.graphite)
                }
                Spacer(minLength: 8)
                Image(systemName: "chevron.right")
                    .font(.footnote.weight(.semibold))
                    .foregroundStyle(Brand.graphite)
            }
            .padding(.horizontal, 18)
            .padding(.vertical, 13)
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
            return model.hasSeenReader ? "Can't reach the reader" : "Add an e-ink reader"
        case .connected:
            return "Reader connected"
        }
    }

    private var statusDetail: String {
        switch model.link {
        case .checking:
            return model.host
        case .offline:
            return model.hasSeenReader ? "Tap to fix it" : "Optional. Tap to set one up."
        case .connected(let battery):
            if let battery {
                return "\(model.host) · Battery \(battery)%"
            }
            return model.host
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
        ZStack(alignment: .bottomTrailing) {
            Group {
                if model.micState == .idle {
                    editor
                } else {
                    liveText
                }
            }
            if model.canUndo && !editing {
                Button {
                    model.undoLastPhrase()
                } label: {
                    Label("Undo", systemImage: "arrow.uturn.backward")
                        .font(.footnote.weight(.semibold))
                        .foregroundStyle(Brand.ink)
                        .padding(.horizontal, 12)
                        .padding(.vertical, 8)
                        .background(Brand.well, in: Capsule())
                }
                .buttonStyle(.plain)
                .padding(12)
                .accessibilityLabel("Undo the last phrase")
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(Brand.card,
                    in: RoundedRectangle(cornerRadius: 24, style: .continuous))
        .clipShape(RoundedRectangle(cornerRadius: 24, style: .continuous))
    }

    /// Editable when the mic is off.
    private var editor: some View {
        TextEditor(text: $model.note)
            .focused($editing)
            .font(.title3)
            .foregroundStyle(Brand.ink)
            .lineSpacing(3)
            .scrollContentBackground(.hidden)
            .padding(.horizontal, 14)
            .padding(.top, 10)
            .overlay(alignment: .topLeading) {
                if model.note.isEmpty {
                    Text("Tap the mic and talk, or type here.")
                        .font(.title3)
                        .foregroundStyle(Brand.faint)
                        .padding(.horizontal, 19)
                        .padding(.top, 18)
                        .allowsHitTesting(false)
                }
            }
    }

    /// Read-only while listening: follows the newest words, with the phrase
    /// still being worked out shown in gray.
    private var liveText: some View {
        ScrollViewReader { proxy in
            ScrollView {
                VStack(alignment: .leading, spacing: 8) {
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

    private var micWorking: Bool {
        model.micState == .preparing || model.micState == .stopping
    }

    private var micLabel: String {
        switch model.micState {
        case .idle: return "Start listening"
        case .preparing: return "Cancel"
        case .listening: return "Stop listening"
        case .stopping: return "Finishing"
        }
    }

    private var controls: some View {
        VStack(spacing: 10) {
            // The waveform is the microphone's real loudness, so it moves only
            // when the phone can hear something.
            if model.micState == .listening {
                WaveformView(meter: model.meter)
                    .frame(height: 58)
                    .padding(.horizontal, 8)
            }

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
                micButton
                Spacer()

                ShareLink(item: model.note) {
                    RoundIcon(symbol: "square.and.arrow.up")
                }
                .buttonStyle(.plain)
                .disabled(model.note.isEmpty)
                .accessibilityLabel("Share the note")
            }
            .padding(.horizontal, 26)

            micCaption
        }
        .padding(.top, 4)
    }

    private var micButton: some View {
        Button {
            UIImpactFeedbackGenerator(style: .medium).impactOccurred()
            model.toggleMic()
        } label: {
            ZStack {
                Bead(tone: .mic, size: 94)
                if micWorking {
                    ProgressView()
                        .tint(.white)
                } else {
                    Image(systemName: model.micState == .listening ? "stop.fill" : "mic.fill")
                        .font(.system(size: 34, weight: .semibold))
                        .foregroundStyle(.white)
                }
            }
        }
        .buttonStyle(.plain)
        .disabled(model.micState == .stopping)
        .accessibilityLabel(micLabel)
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
                return "Downloading the speech model: \(percent)%. This happens once. Tap to cancel."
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

/// The reader's saved notes. Tap one to put it on the page and carry on.
struct SavedNotesView: View {
    @ObservedObject var model: NoteModel
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        List {
            Section {
                ForEach(model.savedNotes) { item in
                    Button {
                        model.openSavedNote(item.id)
                        dismiss()
                    } label: {
                        row(item)
                    }
                    .buttonStyle(.plain)
                }
                .onDelete { offsets in
                    for index in offsets {
                        model.deleteSavedNote(model.savedNotes[index].id)
                    }
                }
            } footer: {
                Text("These are kept on the reader. Tap a note to open it and carry on. Swipe left to delete one.")
            }
        }
        .scrollContentBackground(.hidden)
        .background(Brand.paper.ignoresSafeArea())
        .navigationTitle("All notes")
        .navigationBarTitleDisplayMode(.inline)
        .toolbar {
            ToolbarItem(placement: .topBarTrailing) {
                Button {
                    model.newNote()
                    dismiss()
                } label: {
                    Label("New note", systemImage: "plus")
                }
            }
        }
    }

    private func row(_ item: SavedNote) -> some View {
        let isOpen = item.id == model.currentSavedID
        return VStack(alignment: .leading, spacing: 3) {
            Text(title(item))
                .font(.body.weight(.semibold))
                .lineLimit(1)
            if let preview = item.preview, !preview.isEmpty {
                Text(preview)
                    .font(.subheadline)
                    .foregroundStyle(Brand.graphite)
                    .lineLimit(2)
            }
            Text(isOpen ? "On the page now" : date(item))
                .font(.footnote)
                .foregroundStyle(isOpen ? Brand.accent : Brand.graphite)
        }
        .frame(maxWidth: .infinity, alignment: .leading)
        .contentShape(Rectangle())
        .padding(.vertical, 2)
    }

    private func title(_ item: SavedNote) -> String {
        if let title = item.title, !title.isEmpty {
            return title
        }
        return "Untitled"
    }

    private func date(_ item: SavedNote) -> String {
        guard let updated = item.updated, updated > 0 else { return "" }
        return Date(timeIntervalSince1970: updated).formatted(date: .abbreviated, time: .omitted)
    }
}

// MARK: - Tasks

/// The task list. It is the same list as the reader's Tasks screen: ticking a
/// task there ticks it here, and the other way round.
struct TasksView: View {
    @ObservedObject var model: NoteModel
    @State private var draft = ""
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
            return "Nothing to do yet"
        }
        return "\(doneCount) of \(model.tasks.count) completed"
    }

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                header
                    .padding(.horizontal, 20)
                List {
                    Section {
                        ForEach(model.tasks) { task in
                            row(task)
                        }
                        .onDelete { offsets in
                            model.tasks.remove(atOffsets: offsets)
                        }
                        addRow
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
        }
    }

    // MARK: Header

    private var header: some View {
        VStack(alignment: .leading, spacing: 14) {
            VStack(alignment: .leading, spacing: 6) {
                HStack(alignment: .center) {
                    Text("Tasks")
                        .font(Typeface.display(38))
                        .tracking(-0.4)
                        .foregroundStyle(Brand.ink)
                    Spacer()
                    readerChip
                }
                HStack(alignment: .firstTextBaseline) {
                    Text(summary)
                        .font(Typeface.mono(13, relativeTo: .callout))
                        .foregroundStyle(Brand.graphite)
                    Spacer()
                    if doneCount > 0 {
                        Button("Clear completed") {
                            withAnimation {
                                model.clearFinishedTasks()
                            }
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
        return model.hasSeenReader ? "Offline" : "No reader"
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
        .frame(height: 10)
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
    }

    private var addRow: some View {
        HStack(spacing: 16) {
            Image(systemName: "plus.circle")
                .font(.system(size: 26, weight: .light))
                .foregroundStyle(isFull ? Brand.faint : Brand.accent)
                .onTapGesture {
                    adding = !isFull
                }
                .accessibilityHidden(true)
            TextField(isFull ? "The list is full (40 tasks)" : "Add a task\u{2026}", text: $draft)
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
                    .foregroundStyle(Brand.faint)
                    .multilineTextAlignment(.center)
            }
        }
        .frame(maxWidth: .infinity)
        .padding(.top, 18)
        .textCase(nil)
    }

    private var syncTitle: String {
        if model.isConnected {
            return "Synced with your reader"
        }
        return model.hasSeenReader ? "Can't reach your reader" : "Kept on this iPhone"
    }

    private var syncSymbol: String {
        if model.isConnected {
            return "arrow.triangle.2.circlepath"
        }
        return model.hasSeenReader ? "wifi.slash" : "iphone"
    }

    private func syncDetail(now: Date) -> String {
        guard model.isConnected else {
            return model.hasSeenReader
                ? "Changes are kept here and sent when it is back."
                : "Connect a reader and the list shows on its screen too."
        }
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
    private func submitDraft() {
        let text = draft.trimmingCharacters(in: .whitespacesAndNewlines)
        draft = ""
        guard !text.isEmpty else {
            adding = false
            return
        }
        withAnimation {
            model.addTask(text)
        }
        adding = !isFull
    }

    /// Done keeps whatever was typed as a task, then puts the keyboard away.
    private func finishAdding() {
        withAnimation {
            model.addTask(draft)    // an empty line adds nothing
        }
        draft = ""
        adding = false
        hideKeyboard()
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
                    Task {
                        await model.loadFromReader()
                        dismiss()
                    }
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
                Text("Clearing removes the note from this iPhone and from the reader.")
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
                        .font(Typeface.mono(15, relativeTo: .body))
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
        .confirmationDialog("Clear the note on this iPhone and on the reader?",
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
                    .font(Typeface.mono(16, relativeTo: .body))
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
            LabeledContent("Address") {
                Text(model.readerAddress ?? model.host)
                    .font(Typeface.mono(15, relativeTo: .body))
            }
            if case .connected(let battery) = model.link, let battery {
                LabeledContent("Battery") {
                    Text("\(battery)%")
                        .font(Typeface.mono(15, relativeTo: .body))
                }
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

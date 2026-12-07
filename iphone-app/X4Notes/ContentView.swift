import SwiftUI
import UIKit

struct ContentView: View {
    @StateObject private var model = NoteModel()
    @Environment(\.scenePhase) private var scenePhase
    @FocusState private var editing: Bool
    @State private var showSettings = false

    var body: some View {
        NavigationStack {
            VStack(spacing: 0) {
                statusRow
                Divider()
                if model.micState == .idle {
                    editor
                } else {
                    liveText
                }
                if let problem = model.problem {
                    Text(problem)
                        .font(.footnote)
                        .foregroundStyle(.red)
                        .frame(maxWidth: .infinity, alignment: .leading)
                        .padding(.horizontal, 16)
                        .padding(.vertical, 8)
                }
                micBar
            }
            .navigationTitle("X4 Notes")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .topBarTrailing) {
                    Button {
                        showSettings = true
                    } label: {
                        Image(systemName: "gearshape")
                    }
                    .accessibilityLabel("Settings")
                }
                ToolbarItemGroup(placement: .keyboard) {
                    Spacer()
                    Button("Done") { editing = false }
                }
            }
            .sheet(isPresented: $showSettings) {
                SettingsSheet(model: model)
            }
        }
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

    // MARK: Reader status

    private var statusRow: some View {
        HStack(spacing: 8) {
            Circle()
                .fill(statusColor)
                .frame(width: 8, height: 8)
            Text(statusText)
                .font(.footnote)
                .foregroundStyle(.secondary)
            Spacer()
        }
        .padding(.horizontal, 16)
        .padding(.vertical, 8)
    }

    private var statusText: String {
        switch model.link {
        case .checking:
            return "Looking for the reader at \(model.host)"
        case .offline(let reason):
            return "Can't reach the reader at \(model.host): \(reason)"
        case .connected(let battery):
            if let battery {
                return "Reader connected, battery \(battery)%"
            }
            return "Reader connected"
        }
    }

    private var statusColor: Color {
        switch model.link {
        case .checking: return .gray
        case .offline: return .red
        case .connected: return .green
        }
    }

    // MARK: The note

    /// Editable when the mic is off.
    private var editor: some View {
        TextEditor(text: $model.note)
            .focused($editing)
            .font(.body)
            .padding(.horizontal, 12)
            .padding(.top, 4)
            .overlay(alignment: .topLeading) {
                if model.note.isEmpty {
                    Text("Tap the mic and talk, or type here.")
                        .foregroundStyle(.tertiary)
                        .padding(.horizontal, 17)
                        .padding(.top, 12)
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
                            .foregroundStyle(.secondary)
                    }
                    Color.clear
                        .frame(height: 1)
                        .id("end")
                }
                .font(.body)
                .frame(maxWidth: .infinity, alignment: .leading)
                .padding(16)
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

    // MARK: Mic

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

    private var micBar: some View {
        VStack(spacing: 8) {
            Button {
                editing = false
                model.toggleMic()
            } label: {
                ZStack {
                    Circle()
                        .fill(model.micState == .listening ? Color.red : Color.accentColor)
                        .frame(width: 76, height: 76)
                    if micWorking {
                        ProgressView()
                            .tint(.white)
                    } else {
                        Image(systemName: model.micState == .listening ? "stop.fill" : "mic.fill")
                            .font(.system(size: 30, weight: .semibold))
                            .foregroundStyle(.white)
                    }
                }
            }
            .disabled(model.micState == .stopping)
            .accessibilityLabel(micLabel)

            Text(micCaption)
                .font(.footnote)
                .foregroundStyle(.secondary)
                .multilineTextAlignment(.center)
        }
        .padding(.vertical, 14)
        .padding(.horizontal, 16)
        .frame(maxWidth: .infinity)
        .background(.bar)
    }

    private var micCaption: String {
        switch model.micState {
        case .idle: return "Tap to talk"
        case .preparing: return "Getting ready. The first time, this downloads the speech model. Tap to cancel."
        case .listening: return "Listening. Tap to stop."
        case .stopping: return "Finishing the last phrase"
        }
    }
}

// MARK: - Settings

struct SettingsSheet: View {
    @ObservedObject var model: NoteModel
    @Environment(\.dismiss) private var dismiss
    @State private var host = ""
    @State private var confirmClear = false

    var body: some View {
        NavigationStack {
            Form {
                Section {
                    TextField("x4pro.local", text: $host)
                        .textInputAutocapitalization(.never)
                        .autocorrectionDisabled()
                        .keyboardType(.URL)
                        .onSubmit { model.setHost(host) }
                } header: {
                    Text("Reader address")
                } footer: {
                    Text("Usually x4pro.local. If that doesn't connect, use the number address the reader shows on its start screen, like 192.168.1.20.")
                }

                Section {
                    Button("Replace with the note on the reader") {
                        Task {
                            await model.loadFromReader()
                            dismiss()
                        }
                    }
                    Button("Clear the note", role: .destructive) {
                        confirmClear = true
                    }
                } footer: {
                    Text("Clearing removes the note from this iPhone and from the reader.")
                }
            }
            .navigationTitle("Settings")
            .navigationBarTitleDisplayMode(.inline)
            .toolbar {
                ToolbarItem(placement: .confirmationAction) {
                    Button("Done") {
                        model.setHost(host)
                        dismiss()
                    }
                }
            }
            .confirmationDialog("Clear the note on this iPhone and on the reader?",
                                isPresented: $confirmClear,
                                titleVisibility: .visible) {
                Button("Clear", role: .destructive) {
                    model.clear()
                    dismiss()
                }
            }
            .onAppear {
                host = model.host
            }
        }
    }
}

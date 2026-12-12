import AppIntents
import SwiftUI

@main
struct BolovaatApp: App {
    var body: some Scene {
        WindowGroup {
            ContentView()
        }
    }
}

/// A request to start a note right away. It comes from the Action Button,
/// Siri or the Shortcuts app, and the Notes screen picks it up.
enum QuickCapture {
    @MainActor static var pending = false
    static let asked = Notification.Name("bolovaat.quickCapture")
}

/// "Start a note": opens bolovaat on a new note with the mic listening.
struct StartNoteIntent: AppIntent {
    static let title: LocalizedStringResource = "Start a note"
    static let description = IntentDescription("Opens bolovaat on a new note and starts listening.")
    static let openAppWhenRun = true

    @MainActor
    func perform() async throws -> some IntentResult {
        QuickCapture.pending = true
        NotificationCenter.default.post(name: QuickCapture.asked, object: nil)
        return .result()
    }
}

/// Makes "Start a note" show up in Shortcuts, Spotlight and Siri without any
/// setting up, and so in the Action Button's list of shortcuts.
struct BolovaatShortcuts: AppShortcutsProvider {
    static var appShortcuts: [AppShortcut] {
        AppShortcut(intent: StartNoteIntent(),
                    phrases: ["Start a note in \(.applicationName)",
                              "New \(.applicationName) note"],
                    shortTitle: "Start a note",
                    systemImageName: "mic.fill")
    }
}

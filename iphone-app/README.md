# bolovaat (iPhone)

The iPhone app for [bolovaat](https://harshilshahxyz.github.io/bolovaat/). It was
called X4 Notes until December 2026.

Talk into your iPhone and the words show up on an X4 Pro running the
[X4 Pro Terminal firmware](../native-firmware/x4pro-terminal/). The phone does
the speech-to-text itself (Apple's on-device `SpeechAnalyzer`, iOS 26 and
later), so there is no computer in the loop and no cloud account. A microphone
plugged into the phone, like a clip-on lavalier, is used automatically.

**Status: early (v1).** It builds and runs, and typed notes reach the reader;
that was checked in the iOS Simulator against a real X4 Pro. Dictation has not
been tested on a real iPhone yet, and the simulator can't run the speech model,
so expect fixes there.

## What v1 does

- One note, shown on the phone and mirrored to the reader's **Notes** screen.
- Tap the mic and talk. The phrase still being worked out is gray; it turns
  solid once it settles. Tap again to stop.
- It uses Apple's newer speech model where the phone supports it, and the one
  behind keyboard dictation on older phones.
- Type or edit the note by hand when the mic is off. Edits go to the reader too.
- The note is kept on the phone between launches. If the phone's note is empty
  when it first finds the reader, it loads the reader's saved note.
- If the reader drops off Wi-Fi, the phone keeps the note and sends the latest
  version when the reader is back.
- A reader is optional. Without one the note stays on the phone, and the status
  line at the top offers to set a reader up.
- Settings (gear): reader address and why it can't be reached, replace the
  phone's note with the reader's, clear the note in both places, and links to
  the privacy policy and support page.

Not in v1:

- **Bluetooth.** The firmware already has a
  [Bluetooth text link](../native-firmware/x4pro-terminal/README.md#bluetooth-protocol)
  that works without Wi-Fi. This app doesn't use it yet.
- The reader's live captions view, setting up the reader's Wi-Fi from the
  phone, listening with the phone locked, and more than one note.

## Run it on your iPhone

You need Xcode (the current one needs macOS Tahoe 26.6 or later) and an iPhone
on iOS 26 or later.

1. Open `bolovaat.xcodeproj` in Xcode.
2. In the left sidebar click the blue **bolovaat** project icon, pick the
   **bolovaat** target, then the **Signing & Capabilities** tab. Choose your
   **Team**. If Xcode complains about the bundle identifier, change
   `com.bolovaat.app` to anything unique to you.
3. Plug the iPhone in with a cable and unlock it. The first time, the phone asks
   you to trust the Mac and to turn on **Developer Mode** (Settings > Privacy &
   Security > Developer Mode), which restarts it.
4. Pick your iPhone in the device menu at the top of the Xcode window and press
   **Run** (the play button).
5. On the phone, allow **Local Network** and **Microphone** when asked. The
   first time you tap the mic, iOS downloads the speech model for your language,
   which can take a minute.

The phone and the reader have to be on the same Wi-Fi. The dot in the status
line at the top of the app turns green when it finds the reader at
`x4pro.local`.

## How it talks to the reader

It uses the same routes as the reader's own control page, so the firmware needs
no change:

| Request | Used for |
|---|---|
| `GET /status` | Is the reader there, its battery level, and whether it draws accented letters |
| `GET /text` | Load the saved note |
| `POST /text` (plain text) | Replace the note. The reader saves it about 3 s after the last change |

- **Characters.** The reader's fonts are ASCII, and newer firmware also draws
  Western European accented letters. The app keeps accents when `/status` says
  `"accents": true` and folds them to plain letters otherwise. Curly quotes and
  dashes become plain ones, and emoji are dropped.
- **Length.** The reader keeps the last 3800 characters of a note, so that is
  all the app sends of a longer one. The full note stays on the phone.
- **Pace.** While you talk, the reader is updated when a phrase is finished, or
  after at least 4 new words and 1 second. E-ink is slow to redraw, so sending
  every changed word would only flicker.

## Files

| File | What |
|---|---|
| `bolovaat/Dictation.swift` | Microphone and on-device speech-to-text |
| `bolovaat/ReaderClient.swift` | The HTTP calls to the reader |
| `bolovaat/ReaderText.swift` | Shaping text into what the reader's fonts can show |
| `bolovaat/NoteModel.swift` | The note, the link to the reader, and when to send |
| `bolovaat/ContentView.swift` | The screen and the settings sheet |
| `bolovaat/Info.plist` | Permission messages, permission to use plain HTTP on the local network, and the export-compliance answer (no encryption of its own) |
| `bolovaat/Assets.xcassets` | The app icon and the accent colour |
| `bolovaat/PrivacyInfo.xcprivacy` | Apple's privacy manifest: no tracking, no data collected, and the app's own saved settings |

## App Store

The app is not on the App Store yet. These are the two public pages a listing
needs, and the app links to both from Settings:

- Privacy policy: <https://harshilshahxyz.github.io/bolovaat/privacy.html>
- Support: <https://harshilshahxyz.github.io/bolovaat/support.html>

If the app changes what it does with data, change the privacy page, its date,
and `PrivacyInfo.xcprivacy` together.

## If something goes wrong

- **"Can't reach the reader".** Settings (the gear) says why. "No answer" usually
  means the reader is off or asleep: press its power button. Otherwise check
  both are on the same Wi-Fi, and that the app is allowed under Settings >
  Privacy & Security > Local Network. If `x4pro.local` still doesn't work, put
  the number address from the reader's start screen into the app's settings.
- **The mic stays on "Getting ready".** The first time, iOS downloads the speech
  model, which can take a minute. Tap the button again to cancel. In the iOS
  Simulator this step never finishes; use a real iPhone for dictation.
- **Accented letters arrive without their accents.** The reader is on older
  firmware. Update it and they show properly.
- **The mic reports a speech-to-text permission error.** The app asks for the
  microphone only. If iOS also wants Speech Recognition permission, call
  `SFSpeechRecognizer.requestAuthorization` at the top of `Dictation.start()`.

# bolovaat (iPhone)

The iPhone app for [bolovaat](https://bolovaat.com/). It was
called X4 Notes until December 2026.

Talk into your iPhone and the words show up on an X4 Pro running the
[X4 Pro Terminal firmware](../native-firmware/x4pro-terminal/). The phone does
the speech-to-text itself (Apple's on-device `SpeechAnalyzer`, iOS 26 and
later), so there is no computer in the loop and no cloud account. A microphone
plugged into the phone, like a clip-on lavalier, is used automatically.

<p align="center">
  <img src="../docs/media/app-store/01-notes.png" width="190" alt="bolovaat's Notes screen: Reader connected, a dictated note in three paragraphs, and the mic button">
  <img src="../docs/media/app-store/02-tasks.png" width="190" alt="The Tasks tab: 2 of 4 completed, two tasks ticked off, and Synced with your reader">
  <img src="../docs/media/app-store/03-reader.png" width="190" alt="The E-ink reader screen: Reader connected, its address, battery at 98% and a strong Wi-Fi signal">
</p>
<p align="center"><sub>Notes, Tasks, and the reader's own screen, with an X4 Pro connected. These are from version 1.1; 1.2 changes the mic button and the top of the Notes screen.</sub></p>

**Status: early (v1).** It builds and runs on a real iPhone (checked on iOS 27
against a real X4 Pro): typed and dictated notes reach the reader. Dictation
gets ordinary sentences right and unusual names wrong, which is what the list
of name fixes is for. The saved-notes list, the Tasks tab and the reader finder
are new and have had little use yet.

**This source is version 1.2.** The App Store has 1.1 until 1.2 is through
review. 1.2 has been built and run in the simulator; its changes to starting
and stopping the mic still need a run on a real iPhone.

## What v1 does

**Notes**

- A note, shown on the phone and mirrored to the reader's **Notes** screen.
- Tap the mic and talk. The phrase still being worked out is gray; it turns
  solid once it settles. Tap again to stop. The mic button pulses gently while
  it waits. While it listens, its rings and a waveform follow the microphone's
  real loudness.
- Under the note: a word count, **Undo** for the last phrase, and **Copy**.
- An empty note shows a row of beads and a prompt. Tap it to type.
- It uses Apple's newer speech model where the phone supports it, and the one
  behind keyboard dictation on older phones.
- Type or edit the note by hand when the mic is off (the keyboard button).
  Edits go to the reader too.
- **Names and words** (in Settings): when dictation keeps writing a name
  wrong, add what it writes and what you mean, and it is fixed as you talk.
- The note is kept on the phone between launches. If the reader drops off
  Wi-Fi, the phone sends the latest version when the reader is back, even if
  the app was closed in between.
- The mic stops when you leave the Notes screen (for the Tasks tab or
  Settings) and when the app goes to the background.

**More than one note** (needs the reader; saved notes are kept on it)

- With a reader connected, the Notes screen gets the reader's three controls:
  **All notes**, **Save** and **New note**. All notes lists the reader's saved
  notes: tap one to open it and carry on, swipe left to delete it.
- If you switch notes on the reader itself, the phone follows within a few
  seconds.

**Tasks**

- A second tab with the reader's task list. Add tasks at the top, tap to tick
  them off, swipe right to edit one and left to delete it. **Clear completed**
  asks first. Ticking a task on the reader ticks it on the phone, and the other
  way round. Without a reader the list is kept on the phone.
- The line under the list says whether the reader has your latest changes.
  Changes made while the reader is away are kept, across launches too, and
  sent when it is back.

**The reader**

- A reader is optional. Without one the note stays on the phone.
- Tap the status card at the top to find a reader: the app tries
  `x4pro.local`, then asks each address on your Wi-Fi which one is a reader.
  The same screen says why a reader can't be reached, lists what to check, and
  walks through setting up a new one. Once connected it shows the reader's
  address, battery and Wi-Fi signal, and links to its control page.

Not in v1:

- **Bluetooth.** The firmware already has a
  [Bluetooth text link](../native-firmware/x4pro-terminal/README.md#bluetooth-protocol)
  that works without Wi-Fi. This app doesn't use it yet.
- **Setting up the reader's Wi-Fi from the phone.** For now you join the
  reader's `X4-Terminal-Setup` network in the iPhone's own Wi-Fi settings.
- The reader's live captions view, the timer, and listening with the phone
  locked.

## Run it on your iPhone

You need Xcode (the current one needs macOS Tahoe 26.6 or later) and an iPhone
on iOS 26 or later.

1. Open `bolovaat.xcodeproj` in Xcode.
2. In the left sidebar click the blue **bolovaat** project icon, pick the
   **bolovaat** target, then the **Signing & Capabilities** tab. Choose your
   **Team**. If the menu only says Add Account, sign in with your Apple account
   first. A free account works, but the app then stops opening after 7 days
   until you run it from Xcode again. If Xcode complains about the bundle
   identifier, change `com.bolovaat.app` to anything unique to you.
3. Plug the iPhone in with a cable and unlock it. The first time, the phone asks
   you to trust the Mac and to turn on **Developer Mode** (Settings > Privacy &
   Security > Developer Mode), which restarts it.
4. Pick your iPhone in the device menu at the top of the Xcode window (it shows
   a simulator such as "iPhone 18 Pro" until you change it) and press **Run**
   (the play button).
5. On the phone, allow **Local Network** and **Microphone** when asked. The
   first time you tap the mic, iOS downloads the speech model for your language,
   which can take a minute.

The phone and the reader have to be on the same Wi-Fi. The card at the top of
the app turns green when it finds the reader. If it doesn't, tap the card and
then **Find my reader**.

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
| `bolovaat/ReaderClient.swift` | The HTTP calls to the reader (note, saved notes, tasks), and the search for a reader on the Wi-Fi |
| `bolovaat/ReaderText.swift` | Shaping text into what the reader's fonts can show |
| `bolovaat/NoteModel.swift` | The note, saved notes, tasks, name fixes, the link to the reader, and when to send |
| `bolovaat/ContentView.swift` | Every screen: Notes, All notes, Tasks, Settings, the reader screen, Names and words |
| `bolovaat/Info.plist` | Permission messages, permission to use plain HTTP on the local network, and the export-compliance answer (no encryption of its own) |
| `bolovaat/Assets.xcassets` | The app icon and the accent colour |
| `bolovaat/PrivacyInfo.xcprivacy` | Apple's privacy manifest: no tracking, no data collected, and the app's own saved settings |

## App Store

The app is [on the App Store](https://apps.apple.com/us/app/bolovaat/id6844530296). These are the two public pages
the listing needs, and the app links to both from Settings:

- Privacy policy: <https://bolovaat.com/privacy.html>
- Support: <https://bolovaat.com/support.html>

If the app changes what it does with data, change the privacy page, its date,
and `PrivacyInfo.xcprivacy` together.

## If something goes wrong

- **The mic button does nothing, but typing works.** A Mac is showing or
  controlling the phone's screen: Xcode's Device Hub or iPhone Mirroring. While
  that is on, iOS gives apps silence instead of the microphone. Close it, wait
  for the screen-sharing pill at the top of the phone to go away, and tap the
  mic on the phone itself.
- **A name comes out wrong every time.** The speech model spells what it hears
  the common way. In the app's Settings, open **Names and words** and add what
  it writes and what you mean. A different mishearing needs its own entry.
- **"Reader offline".** Tap the card at the top: the reader screen says
  why. "Nothing answered" usually means the reader is off or asleep: press its
  power button. Otherwise check both are on the same Wi-Fi, and that the app is
  allowed under Settings > Privacy & Security > Local Network. Then tap **Find
  my reader**, which looks for it by address when the name `x4pro.local`
  doesn't work on your network.
- **All notes, Save and New note don't appear.** They need a reader that is
  connected and running firmware with saved notes. Update the reader from the
  [installer page](https://harshilshahxyz.github.io/xteink-terminal/).
- **The mic stays on "Getting ready".** The first time, iOS downloads the speech
  model, which can take a minute. Tap the button again to cancel. In the iOS
  Simulator this step never finishes; use a real iPhone for dictation.
- **Accented letters arrive without their accents.** The reader is on older
  firmware. Update it and they show properly.
- **The mic reports a speech-to-text permission error.** The app asks for the
  microphone only. If iOS also wants Speech Recognition permission, call
  `SFSpeechRecognizer.requestAuthorization` at the top of `Dictation.start()`.

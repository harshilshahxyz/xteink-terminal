<p align="center"><img src="docs/media/logo.svg" width="96" height="96" alt="X4 Pro Terminal logo: an e-reader showing a checked task and a cursor"></p>

# XTeInk Terminal

[![X4 Pro firmware](https://github.com/harshilshahxyz/xteink-terminal/actions/workflows/x4pro.yml/badge.svg)](https://github.com/harshilshahxyz/xteink-terminal/actions/workflows/x4pro.yml)

Turn an Xteink e-reader into a small Wi-Fi e-ink screen for your desk. From any browser you can type notes, keep a to-do list, run a timer, ask Claude (or any model via OpenRouter) or run Python, and it all shows up on the reader. With the [bolovaat](https://bolovaat.com/) iPhone app you can talk instead of typing. You can also mirror a terminal window from your computer.

<p align="center">
  <img src="docs/media/hero.gif" width="640" alt="The X4 Pro screen, rendered by the real firmware: a note typed letter by letter, a sign that says In a meeting, a task getting checked off, a Focus timer counting down, and Python output">
</p>

<table>
  <tr>
    <td align="center" width="50%"><img src="docs/media/demo-weather.gif" width="320" alt="Asking Claude about the weather in Apex, NC; the reader shows Thinking, then Searching the web, then the forecast"><br><sub><b>Ask Claude, with web search.</b> The reader shows Thinking…, then Searching the web…, then the forecast.</sub></td>
    <td align="center" width="50%"><img src="docs/media/demo-christmas.gif" width="320" alt="Asking how many days until Christmas; the reader answers with today's date and the countdown"><br><sub><b>Knows today's date.</b> "How many days till Christmas?"</sub></td>
  </tr>
</table>

<sub>Typing is sped up in the clips. The answers appear at real e-ink speed.</sub>

## What it does (X4 Pro)

The reader joins your Wi-Fi and serves a control page at **http://x4pro.local**. You type on your computer or phone, and the reader shows it.

| | |
|---|---|
| **Notes** | Type in the browser and the text streams to the e-ink screen. Saved on the reader. |
| **More than one note** | **Save** keeps the note you are writing, **New note** starts another, and **All notes** shows every saved note as a sheet you can tap to reopen and carry on. Up to 32, kept on the reader itself (no SD card needed). |
| **Tasks** | A to-do list you manage from the page, shown on the reader as a checklist. Saved on the reader. |
| **Timer** | A countdown in big digits with a progress bar. It runs on the reader, so it keeps going after you close the page. |
| **Frontlight** | Brightness and warm/cool color from the reader (Menu → Light, or hold the Home key) or a slider on the page. Fine steps at the dim end for night reading. |
| **Touchscreen** | A tab bar along the bottom of the reader (Notes, Tasks, Timer, Menu). Tap tasks to check them off, start a timer with a tap, scroll long answers with the arrows. Switching views uses a fast refresh, so the screen answers a tap right away. No laptop needed. |
| **Python** | Write Python in the browser and run it, with auto-indent and indent guides. The code and its output appear on the reader like a terminal, indentation intact. |
| **Ask Claude or any model** | Answers stream onto the reader, with web search for current info like weather and news. Use Claude directly, or any model through OpenRouter. Your own API key, called from your browser. |
| **Clock & battery** | A status bar with the date, time and charge. A hardware clock keeps time while the reader is off. |
| **Power off** | Your list stays on screen with no power, because that's how e-ink works. Press the power button to wake it. |
| **Terminal mirror** | `mac-bridge/x4_tmux_bridge.py` sends a `tmux` pane to the reader. Works on both devices. |
| **Talk to it (iPhone)** | [bolovaat](https://bolovaat.com/) is an iPhone app ([source](iphone-app/)): tap the mic and talk, and the note shows up on the reader. Speech becomes text on the phone itself. Early version, built from source with Xcode. |

<p align="center">
  <img src="docs/media/screens/tasks.png" width="260" alt="To-do list with the clock and battery bar">
  <img src="docs/media/screens/timer.png" width="260" alt="Countdown timer on the reader, with Pause, +1 min and Cancel buttons you can tap">
  <img src="docs/media/screens/python.png" width="260" alt="Python code and output on the reader">
</p>
<p align="center">
  <img src="docs/media/screens/notes-save.png" width="260" alt="A grocery note on the reader with Save and New note buttons under the clock">
  <img src="docs/media/screens/notes-saved.png" width="260" alt="The same note after saving: All notes on the left, a tick and Saved, and New note">
  <img src="docs/media/screens/all-notes.png" width="260" alt="All notes: a New note tile and four saved notes drawn as sheets of paper, one marked On the page now">
</p>
<p align="center"><sub>Reader screens, rendered from the firmware by the host test. The device shows the same pixels.</sub></p>

### Keeping more than one note

1. Write a note the usual way. Once there is text on the Notes page, **Save** and **New note** appear under the clock.
2. Tap **Save** to keep it. It then reads **Saved**, and the note keeps saving itself as you add to it.
3. Tap **New note** for a blank page. The note you were on is kept first, so nothing is lost.
4. Tap **All notes** to see every saved note, and tap one to open it and carry on. The same list is on the control page, where you can also delete notes.

### The control page

<p align="center">
  <img src="docs/media/control-page.png" width="820" alt="Control page on the Python tab: a two_sum function in the editor, and the sidebar mirror showing the same code on the reader with the clock and battery bar">
</p>

The sidebar's **reader mirror** shows the exact image on the e-ink screen, sent by the reader itself. Below it you can change the font (Sans, Serif or JetBrains Mono), the size (S to Huge) and sign mode, and see the battery and Wi-Fi status or turn the reader off. Light and dark themes are included, and it works on phones.

## Talk to it: bolovaat for iPhone

<p align="center">
  <img src="docs/media/app/bolovaat-screens.png" width="620" alt="Two iPhone screenshots. Left: the Notes screen with the reader connected at 92% battery, an empty note, and the mic button. Right: the Tasks tab with an Add a task field.">
</p>
<p align="center"><sub>bolovaat on an iPhone with an X4 Pro connected: Notes and Tasks.</sub></p>

[bolovaat](https://bolovaat.com/) turns the iPhone into the reader's microphone and keyboard. Tap the mic and talk; the words appear on the phone and, a second or two later, on the reader's Notes page. Speech becomes text on the phone itself, so there is no account and nothing goes to a server. It also works with no reader at all, as a place to dictate and keep a note.

- **Notes:** talk or type; a list of fixes handles the names dictation gets wrong.
- **More than one note:** All notes, Save and New note, the same three controls as the reader, for the notes saved on it.
- **Tasks:** the reader's task list on your phone. Tick a task on either one and the other follows.
- **Finding the reader:** the app looks for it on your Wi-Fi by itself and says what is wrong when it can't reach it.

It is not on the App Store yet. To run it now you need a Mac with Xcode and an iPhone on iOS 26 or later:

1. Open `iphone-app/bolovaat.xcodeproj` in Xcode.
2. Click the blue **bolovaat** project icon, pick the **bolovaat** target, open **Signing & Capabilities** and choose your **Team**. A free Apple account works; the app then needs re-running from Xcode every 7 days.
3. Plug the iPhone in, unlock it, and tap **Trust**. Pick it in the device menu at the top of the Xcode window and press **Run** (▶).
4. The first run stops and asks for **Developer Mode**: on the phone, Settings → Privacy & Security → Developer Mode, then let it restart and press Run again.
5. Allow **Microphone** and **Local Network** when the app asks. The first tap on the mic downloads the speech model, which can take a minute.

The phone and the reader have to be on the same Wi-Fi. One thing that catches people out: while a Mac is showing or controlling the iPhone's screen (Xcode's Device Hub, or iPhone Mirroring), apps on the phone get silence from the microphone. Close that and use the phone itself to dictate.

More detail, and what to do when something goes wrong, is in [`iphone-app/README.md`](iphone-app/README.md).

## Pick your device

| Device | Chip | Firmware | Notes, tasks, timer | Ask Claude & Python | Clock & battery | tmux mirror | Touch |
|---|---|---|---|---|---|---|---|
| **Xteink X4 Pro** | ESP32-S3 | [`native-firmware/x4pro-terminal`](native-firmware/x4pro-terminal/README.md) | ✓ | ✓ | ✓ | ✓ | ✓ |
| **Xteink X4** (original) | ESP32-C3 | [`native-firmware/x4-terminal`](native-firmware/x4-terminal/README.md) | — | — | — | ✓ | — |

The two devices aren't interchangeable. The X4 Pro has a different chip, different screen wiring, and a screen controller that varies by production batch, so each one needs its own firmware.

> **X4 Pro status: working on hardware**, tested on one unit (UC8279 screen) including touch. Units with the SSD1677 or UC8179 screen haven't been confirmed yet. Run the touch test once (Menu → Touch test). If you try a different batch or touch misbehaves, please open an issue.

## Install from your browser (X4 Pro)

**[harshilshahxyz.github.io/xteink-terminal](https://harshilshahxyz.github.io/xteink-terminal/)** installs the firmware with no tools to set up. It replaces the reader's current firmware (CrossPoint or stock); your books on the SD card aren't touched.

1. Open that page in **Chrome or Edge on a computer**. Safari, Firefox and phones can't flash firmware.
2. Plug the reader in with a USB-C cable that carries data. If its screen is off, press the power button first: a reader that is off has no USB connection.
3. Click **Install** and pick **USB JTAG/serial debug unit**. Tick **Erase device** the first time only.
4. When it restarts, the reader shows a Wi-Fi network called **X4-Terminal-Setup**. Join it from your phone or computer and pick your home Wi-Fi on the page that opens.
5. Open **http://x4pro.local** on any device on the same Wi-Fi. If that name doesn't work on your network, use the number address the reader shows.

To update, do steps 1 to 3 again with **Erase device unticked**: your notes, saved notes, tasks, settings and Wi-Fi stay. The page is rebuilt from `main` on every change.

## Quick start from source (X4 Pro, macOS)

> **Back up first.** Flashing replaces CrossPoint. The [full guide](native-firmware/x4pro-terminal/README.md) shows how to save your current firmware, with one command, and how to restore it.

```sh
# PlatformIO needs Python 3.10–3.14 (Homebrew's runs on 3.15, which the ESP32 build rejects)
brew install esptool python@3.13
python3.13 -m venv ~/.pio-venv && ~/.pio-venv/bin/pip install platformio

git clone https://github.com/harshilshahxyz/xteink-terminal.git
cd xteink-terminal && git submodule update --init freeink-sdk
cd native-firmware/x4pro-terminal/firmware

ls /dev/cu.*    # plug in the reader and find its usbmodem port
~/.pio-venv/bin/pio run -t upload --upload-port /dev/cu.usbmodem1101   # use the name ls showed
```

Then join the **X4-Terminal-Setup** Wi-Fi network to connect the reader to your home Wi-Fi, and open **http://x4pro.local**.

To skip building, tagged releases include a ready-to-flash `x4pro-terminal-factory.bin`.

### Updating

Your notes, tasks and Wi-Fi survive updates. Wake the reader first (a reader that's off has no USB port), then:

```sh
cd ~/xteink-terminal && git pull && git submodule update --init freeink-sdk
cd native-firmware/x4pro-terminal/firmware
ls /dev/cu.*
~/.pio-venv/bin/pio run -t upload --upload-port /dev/cu.usbmodem1101
```

No `usbmodem` port? See [Troubleshooting](native-firmware/x4pro-terminal/README.md#troubleshooting).

## Where this is going

The reader started as a screen you type to from a browser. The direction now is to make it something you can talk to, with your phone as its microphone and keyboard.

- **Now:** [bolovaat](iphone-app/) on an iPhone. Talk or type, and the note lands on the reader over Wi-Fi. The reader keeps more than one note, and the app lists them, shares the task list, and finds the reader by itself.
- **Next:** setting up the reader's Wi-Fi from the phone, so a new reader never needs the iPhone's Wi-Fi settings. Then the same app over Bluetooth, so it works away from Wi-Fi; the X4 Pro firmware already has the [Bluetooth text link](native-firmware/x4pro-terminal/README.md#bluetooth-protocol) for it.
- **After that:** the App Store, and live captions from the phone's microphone.

## Repository layout

```
native-firmware/
  x4pro-terminal/
    firmware/       X4 Pro firmware (ESP32-S3, FreeInk SDK) and the control page
    test/host/      Compiles the firmware on your computer, checks it, renders its screens
  x4-terminal/      Original X4 firmware (ESP32-C3, GxEPD2)
mac-bridge/         tmux → reader bridge (works with both)
iphone-app/         bolovaat: dictate on an iPhone, the note shows on the X4 Pro (early version)
freeink-sdk/        Hardware layer for the X4 Pro (git submodule)
docs/media/         Photos, demo clips, rendered screens, app screenshots
.github/workflows/  CI: host test + firmware build, binaries attached to releases
```

## Credits

- Original firmware and tmux bridge by [Maddie D. Reese](https://github.com/maddiedreese/xteink-terminal).
- The X4 Pro pinout, screen drivers, touch driver, battery gauge and power handling come from the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) and its reverse-engineering notes.
- [JetBrains Mono](https://www.jetbrains.com/lp/mono/) by JetBrains, under the SIL Open Font License 1.1.
- Python in the browser runs on [Pyodide](https://pyodide.org).
- X4 Pro port, control page, timer, tasks, touch and Claude integration by [@harshilshahxyz](https://github.com/harshilshahxyz).

Not affiliated with Xteink. MIT licensed. See [LICENSE](LICENSE).

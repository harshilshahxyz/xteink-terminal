<img src="../../docs/media/logo.svg" width="72" height="72" align="right" alt="">

# XTeInk X4 Pro Terminal

Firmware that turns the **Xteink X4 Pro** into a small Wi-Fi e-ink screen. You can show notes, a to-do list, answers from Claude, or a mirrored terminal on it. You control it from a page in any browser at **http://x4pro.local**.

<p align="center">
  <img src="../../docs/media/screens/tasks.png" width="380" alt="Reader showing the date, time and battery bar above a to-do checklist">
  <img src="../../docs/media/screens/timer.png" width="380" alt="Reader showing a 20:37 countdown labeled Focus with a progress bar">
</p>
<p align="center"><sub>Rendered by the host test from the real firmware code. The reader shows the same pixels.</sub></p>

The X4 Pro is a different device from the original X4: it uses an ESP32-S3 instead of an ESP32-C3, its display pins are different, and its screen controller depends on the production batch (SSD1677, UC8179 or UC8279). This port talks to the hardware through the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk), the same layer CrossPoint uses on the X4 Pro. The SDK has the confirmed pinout and picks the right screen driver at boot.

> **Status:** working on real hardware, including touch (one UC8279 unit so far). Other batches haven't been confirmed. If you try one, please open an issue with the **Screen** line from the Device panel.

## Features

**On the reader**
- **Clock and battery bar:** the date, time, battery percentage and a charging bolt. The board's hardware clock keeps time while the reader is off.
- **Notes:** whatever you type on the page, saved on the reader, so it comes back after a restart.
- **Saved notes:** once there is something on the Notes page, a bar under the clock has **Save** and **New note**. Save keeps the note in the reader's own storage (up to 32, no SD card needed) and then reads **Saved**; New note keeps it and starts a blank one. **All notes** shows every saved note as a sheet of paper: tap one to open it and carry on. A saved note that is open keeps saving as it changes, and nothing is thrown away when you switch.
- **Tasks:** a to-do checklist. Open tasks are listed first and finished ones are crossed out. It's also saved on the reader.
- **Claude answers:** streamed onto the screen as they're written. They don't overwrite your notes.
- **Live captions:** speech as it's said, with an optional translation under each line in italics, newest at the bottom like subtitles. Sent by a laptop script ([pocket-ai `tools/captions`](https://github.com/harshilshahxyz/pocket-ai/tree/main/tools/captions): speech-to-text and translation run offline on the Mac) or by a phone over Bluetooth.
- **Accented letters:** á é í ó ú ñ ü ç à è ê ö å ø ¿ ¡ and the rest of Western European Latin-1 show properly in notes, tasks, answers and captions. (ß, æ and þ are spelled out as ss, ae and th; the terminal view stays ASCII.)
- **Bluetooth:** a phone can send text and captions to the reader over Bluetooth Low Energy. Turn it on under **Device → Bluetooth**, then use the [Bluetooth test page](https://harshilshahxyz.github.io/xteink-terminal/ble.html) in Chrome or Edge (it can also caption from the phone's mic).
- **Timer:** a countdown in large digits with a progress bar and the time it ends. It runs on the reader, so it keeps going after you close the browser.
- **Python output:** code and its output in a terminal-style monospace view. Indentation is kept: dotted guides mark each level, and a long line wraps under a ↳ hook instead of jumping to the left edge.
- **Power off:** the current page stays on screen with an "Off" footer. E-ink needs no power to hold an image, so your to-do list stays readable while the reader sleeps. It also turns itself off at 3% battery.
- **Text styles:** Sans, Serif or Mono (JetBrains Mono) in five sizes, plus Center (sign mode) and Invert. Settings are remembered.
- **Frontlight:** brightness and warmth (cool white to warm), from **Menu → Light** on the reader, the **Light** panel on the page, or by holding the Home key to switch it on or off. Remembered across restarts, and always switched off when the reader turns off.
- **Touchscreen:** a tab bar along the bottom (Notes, Tasks, Timer, Draw, Menu) with up/down arrows when there's more to scroll. You choose which views are on the tab bar and what's in the menu, from **Menu → Edit** on the reader or **Display** on the page. Tap a task to check it off (the page updates within a few seconds), and tap timer presets and buttons. See [Touch](#touch). Switching views (a tab tap, a swipe, the menu) uses a fast refresh instead of a full one, so the screen answers a touch right away; every sixth switch is a full refresh to clear ghosting.
- **Draw:** write or sketch with a capacitive stylus or a finger. The ink follows the pen, a resting hand leaves no marks once the pen is down, and there's an eraser, Undo and Clear. The drawing is kept on the reader, stays on screen when it's off, and can be saved as a picture from the page. See [Draw](#draw).
- **Quick refresh:** a small change, like a ticked task, a typed word or a pen stroke, refreshes only the rows that changed instead of the whole panel, which is several times quicker. A redraw that changes nothing on screen skips the refresh. This is on for the UC8279 screen, and can be turned off under **Display → Quick refresh for small changes**.

**On the page** (http://x4pro.local, or the IP address shown on the reader)
- **Notes** tab: type and it streams to the reader. **Save** and **New note** under the box do what the reader's own buttons do, and the saved notes are listed there to open or delete.
- **Tasks** tab: add, check off, edit, drag to reorder, and clear completed tasks.
- **Timer** tab: presets (5, 15, 25, 50 min) or a custom length, an optional label, and pause, +1 min and cancel.
- **Python** tab: write Python and run it. The editor indents like a code editor: Enter keeps the indentation (one level in after a colon, one out after `return`), Tab and Shift+Tab move whole selected lines, Backspace removes a level, and guides show each level. It runs in your browser (Pyodide, downloaded on the first run, so it needs internet), and the code and output appear on the reader.
- **Reader mirror:** the sidebar shows the exact image on the e-ink screen, sent by the reader itself.
- **Ask** tab: ask Claude, or any model on OpenRouter, optionally with web search and with your notes and tasks as context. It uses your own API key, called straight from your browser, so the reader never sees it.
- **Display** and **Device** panels: fonts and sizes, quick refresh, what's on the reader's tab bar and menu, battery, Wi-Fi signal, screen controller, full refresh, reset Wi-Fi, turn off, tap to wake, the touch test, the drawing (open, save as a PNG, clear) and Bluetooth.

The page sets the reader's clock and time zone every time you open it, and the reader also syncs from the internet (NTP).

**Buttons**

| Button | Press | Hold |
|---|---|---|
| Power | Switch between Notes and Tasks | 1.5 s: turn off. Press again to wake. |
| Right | Full refresh (clears ghosting). On the timer: pause or resume. | |
| Left | Next text size | 1 s: show the reader's address. On the timer: cancel. |

**Touch**

Everything is on screen: a tab bar along the bottom with **Notes**, **Tasks**, **Timer**, **Draw** and **Menu**, and **▲ ▼** arrows at its right end whenever there's more to scroll (a hollow arrow means you're at that end). While a timer runs, its tab shows the minutes left, like **14 min**. You can hide the bar under **Display → Touch buttons on the reader**; its views then show up in the menu.

**Choosing what's there.** **Menu → Edit** on the reader lists everything twice: once for the tab bar (Notes, Tasks, Timer, Draw) and once for the menu (those four plus Light, Text size, Full refresh, Address, Touch test and Turn off). Tap a name to add it (filled) or remove it. Menu itself always stays on the tab bar. The page has the same choice under **Display → Tab bar on the reader / Menu on the reader**. A view that's on neither is out of the way, and left/right swipes skip it too. Out of the box, the four views are on the tab bar and the six settings are in the menu.

The tabs, the arrows and everything on Menu and Light act the moment your finger lands, not when it lifts. Tasks, timer buttons and saved notes still act on the lift, so a swipe that starts on one stays a swipe. Touch is read on its own task every 4 ms, so a tap made while the screen is refreshing is still caught.

| Gesture | Where | Does |
|---|---|---|
| Tap | Tab bar | Switches view. **Menu** opens the menu; tap it again to close. **Draw** opens the drawing. |
| Tap | A task | Checks it off, or back on. Saved, and the page picks it up. |
| Tap | Timer screen | Presets (5, 15, 25, 50 min) when no timer is running; Pause/Resume, +1 min and Cancel while it runs; Again or Dismiss when it ends. Tapping the digits also pauses. |
| Tap | Menu | Whatever you've put there. Out of the box: Light, Text size (cycles S to Huge), Full refresh, Address (shows how to reach the page), Touch test, Turn off. **Edit** chooses what's on the menu and the tab bar. |
| Tap | Light screen | Dimmer / Brighter and Cooler / Warmer step buttons, or tap anywhere on a bar to jump there |
| Swipe left / right | Anywhere | Shortcut: next / previous view, including the last answer if there is one |
| Swipe up / down | Notes, answers, tasks | Shortcut for the arrows: a page at a time |
| Draw | Draw | Pen or finger on the paper leaves ink. Swipes draw too, so use the tabs or the Home key to leave. |
| Home key | Anywhere | Shortcut for Menu |
| Hold Home key | Anywhere | Frontlight on or off |

<p align="center">
  <img src="../../docs/media/screens/draw.png" width="260" alt="Draw: Pen, Eraser, Undo and Clear along the top, and a pen sketch of mountains, a flag, birds and the sun">
  <img src="../../docs/media/screens/timer-presets.png" width="260" alt="Timer presets: 5, 15, 25 and 50 minute buttons">
  <img src="../../docs/media/screens/timer.png" width="260" alt="Running timer with Pause, +1 min and Cancel buttons">
  <img src="../../docs/media/screens/menu.png" width="260" alt="Menu: six tiles with icons, for Light at 55%, Text size M, Full refresh, Address with the reader's IP, Touch test and Turn off, and an Edit button">
  <img src="../../docs/media/screens/menu-edit.png" width="260" alt="Edit menu: names to tap on or off, in a row for the tab bar and two rows for the menu">
  <img src="../../docs/media/screens/captions.png" width="260" alt="Live captions: English lines, each followed by its Spanish translation in italics behind a rule">
  <img src="../../docs/media/screens/accents.png" width="260" alt="Notes in Spanish, French, German and Danish with accented letters">
  <img src="../../docs/media/screens/light.png" width="260" alt="Light screen with brightness and warmth sliders">
</p>

**If taps land in the wrong place, run the touch test.** Open it from **Menu → Touch test** or **Device → Touch test** on the page, then tap the circle in the top-left corner. That one tap sets which way the touch panel is mounted. Then tap around: each dot should land under your finger. Tap **Done** when you're finished.

**Tap to wake** (Device panel, off by default) keeps the touch controller powered while the reader is off, so a tap wakes it like the power button does. It uses more battery while off, and it never arms after a low-battery shutdown.

### Draw

Tap **Draw** in the tab bar. Below the tool bar is paper: write or sketch on it with a stylus or a finger.

- **Which stylus:** the X4 Pro has a capacitive touchscreen (a GT911, made for fingers), so it needs a capacitive stylus: a rubber or mesh tip about 5 mm or wider, or a battery-powered "universal" stylus made for any phone or tablet. Fine plastic tips, and pens made for one brand of tablet (Apple Pencil, Surface Pen, S Pen, Wacom EMR), don't work with this kind of screen. There's no pressure, tilt or hover.
- **Resting your hand:** put the pen down first, then rest your hand. While the pen is down, other contacts leave no ink; when several land at once, the highest one is the pen. A hand that lands before the pen is taken for the pen, so lift it and start again.
- **Tools:** **Pen** and **Eraser** switch what the pen does. **Undo** takes back the last stroke or Clear (up to 8 steps). **Clear** empties the page, and Undo brings it back.
- **How quick:** each burst of ink goes to the panel as a window of just the rows the pen covered, while touch keeps being read in the background, so the line catches up with the pen a moment later. Strokes never cause a full-screen flash; the next view change, or the Right button, clears any ghosting.
- **Kept on the reader:** the drawing is saved to the reader's storage a couple of seconds after you lift the pen (compressed, a few KB for a page of writing), when you leave Draw, and before it turns off. If the reader is off with Draw on screen, the drawing stays there, and it comes back to Draw when it wakes.
- **On the page:** **Device → Drawing** has *Draw on the reader*, *Save as picture* (a PNG, black ink on white) and *Clear drawing*. `GET /sketch.bmp` returns the drawing as a 1-bit BMP; `POST /sketch` takes `{"clear":true}`, `{"undo":true}` or `{"open":true}`. `POST /sketch/stroke` takes a stroke drawn somewhere else, as `{"points":[x0,y0,x1,y1,...]}` in screen pixels (with `"erase":true` to rub out, and `"join":true` to carry on the stroke before it); the bolovaat iPhone app draws this way. `GET /status` says `"sketch":{"strokes":true}` on firmware that has it.

### How the screen refreshes

A whole-panel fast refresh on this glass takes about half a second, and it runs in the background so the reader keeps answering the page meanwhile. On the UC8279 screen, a small change (half the rows or fewer, or any new ink in Draw) instead goes out as a window: the panel scans only those rows, which is several times quicker, and it doesn't flash. The SSD1677 and UC8179 batches keep the whole-panel refresh until they've been tried with this firmware. Every refresh is logged on the serial monitor (`pio device monitor`) with its time, for example `Refresh: window 504x40 at 96,300 in 140 ms`, so you can compare.

The original `mac-bridge/x4_tmux_bridge.py` still works unchanged. It sends terminal frames to `POST /frame`.

## Setup on a Mac

> **Easier:** [install from your browser](https://harshilshahxyz.github.io/xteink-terminal/) in Chrome or Edge, with nothing to set up. The steps below are for building it yourself, and for making a backup first.

### 1. Install the tools and get the code

PlatformIO needs Python 3.10–3.14. Homebrew's `platformio` runs on Python 3.15, which the ESP32 platform rejects, so install it in a Python 3.13 virtual environment:

```sh
brew install esptool python@3.13
python3.13 -m venv ~/.pio-venv && ~/.pio-venv/bin/pip install platformio
alias pio=~/.pio-venv/bin/pio
git clone https://github.com/harshilshahxyz/xteink-terminal.git
cd xteink-terminal
git submodule update --init freeink-sdk
cd native-firmware/x4pro-terminal/firmware
```

### 2. Connect the reader and back up its firmware

Plug the reader in with its magnetic cable and check for a serial port:

```sh
ls /dev/cu.*
```

You need a `/dev/cu.usbmodem…` entry. If it isn't there:

1. **Make sure CrossPoint isn't in USB Drive mode.** Back out of any File Transfer or USB screen to the home screen, then turn the reader fully off and on again. In USB Drive mode the reader shows up as a drive (`CrossPoint_X4_Pro` in `ioreg -p IOUSB`), not as a serial port.
2. If it still isn't there, try download mode: hold **Left** (GPIO0, the ESP32-S3 boot pin) while powering on, then let go.
3. As a last resort, use CrossPoint's flash tools at crosspointreader.com.

Then back up the whole 16 MB flash. This takes about a minute and a half:

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX read-flash 0 0x1000000 ~/x4pro-backup.bin
ls -l ~/x4pro-backup.bin   # should be 16777216 bytes
```

Keep a second copy somewhere safe. Older esptool versions spell the commands `read_flash` and `write_flash`.

### 3. Build and flash

```sh
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

If it says the port is busy, close anything else using it (a `pio device monitor` window, a browser tab connected to the reader, CrossPoint Sync), then try again. Check with `lsof /dev/cu.usbmodemXXXX`.

Replace `usbmodemXXXX` with the exact name `ls /dev/cu.*` showed, such as `usbmodem1101`. Run `pio` from the `firmware` folder; anywhere else it says *Not a PlatformIO project*.

Once this firmware is installed, the reader shows up as `/dev/cu.usbmodem…` whenever it's awake, so future flashes need no special steps. When it's turned off, USB goes away with it: press the power button first.

**Updating later:** `git pull && git submodule update --init freeink-sdk` in the repo, then run the same `pio run -t upload` command. Notes, tasks, settings and Wi-Fi are kept.

**Prebuilt binaries:** every tagged release has `x4pro-terminal-factory.bin` attached, so you can flash without building. After backing up, run:

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0x0 x4pro-terminal-factory.bin
```

### 4. Connect it to Wi-Fi

The first time it boots, the reader says **WiFi setup**. Join the network **X4-Terminal-Setup** from your phone or Mac, pick your home Wi-Fi and enter its password. The reader then shows its address.

### 5. Use it

Open **http://x4pro.local** in a browser. If your network doesn't support `.local` names, use the IP address shown on the reader. To see the address again, hold **Left** for a second.

### Getting an API key

Open **AI settings** on the page and pick a provider.

- **Claude:** create a key in the Claude Console (console.anthropic.com → API keys) and paste it in. API use is billed to your Console account. Haiku is the fastest and cheapest model. Web search adds about $0.01 per search. If your organization's admin has turned web search off, untick **Web search**.
- **OpenRouter:** create a key at openrouter.ai (Settings → Keys) and paste it in. The model box suggests every model OpenRouter lists as you type; `openrouter/auto` lets OpenRouter choose. Web search uses OpenRouter's web search tool and is billed by OpenRouter. If the model you pick can't use tools, the page asks again without web search.

Each provider keeps its own key in the browser, so you can switch back and forth.

## Going back to CrossPoint

Restore your backup:

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0 ~/x4pro-backup.bin
```

You can also flash the latest CrossPoint from crosspointreader.com. Your microSD card isn't touched either way.

## Testing without a reader

`test/host/run.sh` compiles the real firmware (`src/main.cpp`) on your computer against small stand-ins for the hardware. It drives the firmware through its HTTP handlers, checks the behavior, and renders each reader screen to `test/host/out/*.png`. It needs only `g++` and `git`, and it runs in CI on every push.

```sh
native-firmware/x4pro-terminal/test/host/run.sh
```

## HTTP API

| Method | Path | Body | Effect |
|---|---|---|---|
| GET | `/` | | The control page |
| GET | `/status` | | JSON with the battery, time, mode, style, IP, signal, screen controller, touch and Bluetooth settings, and what this build can show (`accents`, `captions`). `rev` and `todosRev` go up when something changes on the reader, so the page knows to refresh. |
| POST | `/text` | plain text | Sets Notes, saved on the reader, and shows them |
| POST | `/text?save=0` | plain text | Shows the text once without saving it (used for Claude answers). Add `&mono=1` for monospace (used for Python), or `&captions=1` for live captions: each line is a line of speech, a line starting `> ` is its translation, a blank line separates them. |
| GET | `/text` | | The note on the page |
| GET | `/notes` | | The saved notes, newest first: `{"current":3,"saved":true,"rev":5,"max":32,"notes":[{"id":3,"title":"...","updated":1765000000,"chars":120}]}`. `current` is the saved note on the page (0 if the page isn't saved yet); `rev` changes whenever the page is swapped for another note. |
| POST | `/notes/save` | | Keeps the page in the saved notes. A saved note that is open keeps following the page after that. |
| POST | `/notes/new` | | Keeps the page, then starts a blank one |
| POST | `/notes/open?id=3` | | Keeps the page, then puts saved note 3 on it |
| POST | `/notes/delete?id=3` | | Deletes saved note 3. These four answer with the same JSON as `GET /notes`; `507` means the saved notes are full (32). |
| POST | `/todos` | `[{"t":"Buy milk","d":false}]` | Replaces the task list (up to 40 tasks), saves it and shows it. Add `?show=0` to save without switching the view. |
| GET | `/todos` | | The saved task list |
| POST | `/view` | `{"view":"notes"\|"todo"\|"timer"\|"info"\|"touch"}` | Switches what the reader shows (`touch` opens the touch test) |
| POST | `/light` | `{"on":true,"brightness":40,"warmth":60}` (any subset) | Frontlight. Brightness 1 to 100, warmth 0 (cool) to 100 (warm). Setting a brightness turns it on. Saved. |
| POST | `/touch` | `{"wake":true}` or `{"test":true}` | Tap-to-wake setting (saved), or open the touch test |
| POST | `/ble` | `{"on":true}` | Bluetooth text link on or off (saved). Turning it off stops advertising at once; the radio is released at the next restart. |
| POST | `/style` | `{"font":"serif","size":"l","center":false,"invert":false,"statusBar":true}` | Text style. Send any subset of fields. Saved. |
| POST | `/time` | `{"epoch":1795870000,"offset":-300,"clock24":false}` | Sets the clock and the UTC offset in minutes. The page sends this automatically. |
| POST | `/frame` | `{"cols":56,"rows":["..."],"cursor":[x,y]}` | Terminal frame (the original bridge protocol) |
| POST | `/timer` | `{"action":"start","seconds":1500,"label":"Focus"}` | Starts a countdown. Other actions: `pause`, `resume`, `cancel`, and `add` with `seconds`. |
| GET | `/screen.bmp` | | The current screen as a 1-bit 800 × 480 BMP (the reader mirror) |
| POST | `/refresh` | | Full refresh |
| POST | `/power/off` | | Turns off. Press the power button to wake. |
| GET | `/reset-wifi` | | Clears saved Wi-Fi and reboots into setup |

## Bluetooth protocol

Service `7a3e0001-5c1d-4b8e-9f2a-3c6d8e1f0a42` (the reader advertises as **X4 Pro Terminal**):

| Characteristic | UUID | Properties | Value |
|---|---|---|---|
| text | `7a3e0002-5c1d-4b8e-9f2a-3c6d8e1f0a42` | write, write without response | One flags byte, then UTF-8. Flags: `0x01` start, `0x02` end, `0x04` captions. A short message is one write with `0x03` (or `0x07` as captions); a long one is `0x01` + part, `0x00` + part..., `0x02` + last part. The finished text is shown like `POST /text?save=0`. |
| status | `7a3e0003-5c1d-4b8e-9f2a-3c6d8e1f0a42` | read, notify | `{"battery":82,"charging":false,"mode":"answer"}`, notified every 10 s while connected |

The reader still joins Wi-Fi at startup; Bluetooth runs alongside it.

## Troubleshooting

- **No `/dev/cu.usbmodem…` port.** Check in this order:
  1. The reader is probably off. Press the power button; the port appears once it wakes.
  2. Check the cable: plug straight into the Mac (no hub) with a cable that carries data. `system_profiler SPUSBDataType | grep -i jtag` should print *USB JTAG/serial debug unit*.
  3. Force download mode, which works whatever the firmware is doing. Unplug, hold **Left**, plug back in and tap **Power**, and keep holding Left for 2 more seconds. Flash, then tap Power to start it.
- **`Not a PlatformIO project`.** You're not in the firmware folder: `cd ~/xteink-terminal/native-firmware/x4pro-terminal/firmware`.
- **`could not open port … usbmodemXXXX`.** `XXXX` is a placeholder. Use the real name from `ls /dev/cu.*`.

- **The screen stays blank after flashing.** Run `pio device monitor` and look for the `Display:` line, which names the detected controller. Open an issue and include it.
- **Ghosting or faint text.** Press Right or **Full refresh**. The reader also does a full refresh automatically every 40 updates, and on every sixth change of view.
- **The time is wrong.** Open the page once; it sets the clock and time zone. After daylight saving changes, open the page again to update the offset.
- **The battery shows unknown.** The fuel gauge needs a moment after the first boot. Check again a minute later.
- **`x4pro.local` doesn't load.** Some networks block `.local` names. Use the IP address instead: hold Left on the reader to show it.
- **Battery life.** Wi-Fi stays on while the reader is awake, so expect hours, not weeks. Turn it off when you're done; the screen keeps showing your list.
- **Taps land in the wrong place.** Run the touch test (Menu → Touch test) and tap the circle. If the touchscreen doesn't respond at all, check `pio device monitor` for the `Touch:` line at boot and open an issue with it.
- **The page doesn't show a task I checked on the reader.** It polls every 3 seconds while the tab is visible. If you were editing a task at that moment, it updates when you click out.
- **The fonts are ASCII only.** Curly quotes, dashes and bullets are swapped for plain ones. Emoji and accented letters are dropped.

## Credits

[JetBrains Mono](https://www.jetbrains.com/lp/mono/) is used under the SIL Open Font License 1.1 (`firmware/src/fonts/OFL-JetBrainsMono.txt`). The reader's sizes were generated with Adafruit's `fontconvert`.

The original firmware and bridge are by [Maddie D. Reese](https://github.com/maddiedreese/xteink-terminal) (MIT). The X4 Pro pinout, screen drivers, battery gauge, real-time clock and power handling come from the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) (MIT) and its reverse-engineering notes.

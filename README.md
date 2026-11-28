# XTeInk Terminal

[![X4 Pro firmware](https://github.com/harshilshahxyz/xteink-terminal/actions/workflows/x4pro.yml/badge.svg)](https://github.com/harshilshahxyz/xteink-terminal/actions/workflows/x4pro.yml)

Turn an Xteink X4 or X4 Pro e-reader into a small Wi-Fi e-ink screen. Type notes, keep a to-do list, or ask Claude from any browser, and it all shows up on the reader. You can also mirror a terminal window from your computer.

<p align="center">
  <img src="docs/media/hero.jpg" width="640" alt="Typing on a MacBook in the browser; the words WE OUT HERE appear on the X4 Pro e-ink screen beside it">
</p>

<table>
  <tr>
    <td align="center" width="50%"><img src="docs/media/demo-weather.gif" width="320" alt="Asking Claude about the weather in Apex, NC; the reader shows Thinking, then Searching the web, then the forecast"><br><sub><b>Ask Claude, with web search.</b> The reader shows Thinking…, then Searching the web…, then the forecast.</sub></td>
    <td align="center" width="50%"><img src="docs/media/demo-christmas.gif" width="320" alt="Asking how many days until Christmas; the reader answers with today's date and the countdown"><br><sub><b>Knows today's date.</b> "How many days till Christmas?"</sub></td>
  </tr>
</table>

<sub>Typing is sped up in the clips. The answers appear at real e-ink speed.</sub>

## Pick your device

| Device | Chip | Firmware | Notes & tasks | Ask Claude | Clock & battery | tmux mirror |
|---|---|---|---|---|---|---|
| **Xteink X4 Pro** | ESP32-S3 | [`native-firmware/x4pro-terminal`](native-firmware/x4pro-terminal/README.md) | ✓ | ✓ | ✓ | ✓ |
| **Xteink X4** (original) | ESP32-C3 | [`native-firmware/x4-terminal`](native-firmware/x4-terminal/README.md) | — | — | — | ✓ |

The two devices aren't interchangeable. The X4 Pro has a different chip, different screen wiring, and a screen controller that varies by production batch, so each one needs its own firmware.

> **X4 Pro status: working on hardware**, tested on one unit. Other production batches use different screen controllers and haven't been confirmed yet. Back up your current firmware before flashing. The guide shows how.

## How it works

The reader joins your Wi-Fi and serves a control page at **http://x4pro.local**. Everything you'd want to type stays on your computer or phone. The reader just shows it.

- **Notes:** type in the browser and the text streams to the e-ink screen. It's saved on the reader.
- **Tasks:** a to-do list you manage from the page, shown on the reader as a checklist.
- **Ask Claude:** answers stream onto the reader, with web search for current info. It uses your own API key, called from your browser.
- **Timer:** a countdown on the reader in big JetBrains Mono digits. It keeps running without the browser.
- **Python:** write Python in the browser and see the code and output on the reader.
- **Reader mirror:** the page shows exactly what's on the e-ink screen.
- **Clock and battery:** a status bar with the date, time and charge. A hardware clock keeps time while the reader is off.
- **Power off:** your list stays on screen with no power, because that's how e-ink works.
- **Terminal mirror:** a Python bridge (`mac-bridge/x4_tmux_bridge.py`) sends a `tmux` pane to the reader. This works on both devices.

<p align="center">
  <img src="docs/media/screens/tasks.png" width="300" alt="To-do list with clock and battery bar">
  <img src="docs/media/screens/timer.png" width="300" alt="Countdown timer on the reader">
  <img src="docs/media/screens/python.png" width="300" alt="Python code and output on the reader">
</p>

## Quick start (X4 Pro)

```sh
git clone https://github.com/harshilshahxyz/xteink-terminal.git
cd xteink-terminal && git submodule update --init freeink-sdk
cd native-firmware/x4pro-terminal/firmware
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

For backup, flashing, Wi-Fi setup and getting back to CrossPoint, follow the full guide in [`native-firmware/x4pro-terminal`](native-firmware/x4pro-terminal/README.md).

## Repository layout

```
native-firmware/
  x4pro-terminal/   X4 Pro firmware (ESP32-S3, FreeInk SDK)
    test/host/      Compiles the firmware on your computer and renders its screens
  x4-terminal/      Original X4 firmware (ESP32-C3, GxEPD2)
mac-bridge/         tmux → reader bridge (works with both)
freeink-sdk/        Hardware layer for the X4 Pro (git submodule)
docs/media/         Screenshots and demo video
```

## Credits

- Original firmware and tmux bridge by [Maddie D. Reese](https://github.com/maddiedreese/xteink-terminal).
- The X4 Pro pinout and screen drivers come from the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) and its reverse-engineering notes.
- X4 Pro port and typing page by [@harshilshahxyz](https://github.com/harshilshahxyz).

Not affiliated with Xteink. MIT licensed. See [LICENSE](LICENSE).

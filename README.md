# XTeInk Terminal

Turn an Xteink X4 or X4 Pro e-reader into a small Wi-Fi e-ink screen for your words. Type in a browser and it shows up on the reader. Or mirror a terminal window from your computer.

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

| Device | Chip | Firmware | Typing page | Ask Claude | tmux mirror |
|---|---|---|---|---|---|
| **Xteink X4 Pro** | ESP32-S3 | [`native-firmware/x4pro-terminal`](native-firmware/x4pro-terminal/README.md) | ✓ | ✓ | ✓ |
| **Xteink X4** (original) | ESP32-C3 | [`native-firmware/x4-terminal`](native-firmware/x4-terminal/README.md) | — | — | ✓ |

The two devices aren't interchangeable. The X4 Pro has a different chip, different screen wiring, and a screen controller that varies by production batch, so each one needs its own firmware.

> **X4 Pro status: working on hardware**, tested on one unit. Other production batches use different screen controllers and haven't been confirmed yet. Back up your current firmware before flashing. The guide shows how.

## How it works

The reader joins your Wi-Fi and runs a tiny web server. Everything else stays on your computer.

- **Typing page (X4 Pro).** Open `http://<reader-ip>/` in any browser and type. The text streams to the e-ink screen as you type, with your choice of font and size.
- **Ask Claude (X4 Pro).** Ask a question on the same page and the answer streams onto the reader. It uses your own API key, called straight from your browser.
- **Terminal mirror (both devices).** Run a terminal inside `tmux`. A small Python bridge (`mac-bridge/x4_tmux_bridge.py`) sends the pane to the reader whenever it changes.

E-ink isn't instant. Fast updates take a fraction of a second, and full refreshes take about 1.7 seconds.

## Quick start (X4 Pro)

```sh
git clone --recursive https://github.com/harshilshahxyz/xteink-terminal.git
cd xteink-terminal/native-firmware/x4pro-terminal/firmware
pio run
```

For backup, flashing, Wi-Fi setup and getting back to CrossPoint, follow the full guide in [`native-firmware/x4pro-terminal`](native-firmware/x4pro-terminal/README.md).

## Repository layout

```
native-firmware/
  x4pro-terminal/   X4 Pro firmware (ESP32-S3, FreeInk SDK)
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

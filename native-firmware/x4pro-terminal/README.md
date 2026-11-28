# XTeInk X4 Pro Terminal

A port of the XTeInk Terminal firmware to the **Xteink X4 Pro**.

The X4 Pro is a different device from the original X4. It uses an ESP32-S3 instead of an ESP32-C3, its display pins are different, and its screen controller depends on the production batch (SSD1677, UC8179 or UC8279). The original firmware can't drive it. This port does its display bring-up through the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk), the same hardware layer CrossPoint uses on the X4 Pro. The SDK has the confirmed pinout and picks the right screen driver when the reader boots.

> **Status: experimental.** It hasn't been fully tested on a real X4 Pro yet. Back up your current firmware first (step 2) so you can always go back.

## What it does

Open `http://<reader-ip>/` on any computer or phone on the same Wi-Fi. The page has two tabs:

- **Write.** Type, and the text streams to the reader as you go. Only one update is in flight at a time, and the newest text always wins, so the screen keeps up with the panel's real refresh speed.
- **Ask Claude.** Ask a question and the answer streams onto the reader. Tick **Include my notes** to ask about what you wrote, and use **Keep in notes** to save the answer to the Write tab. **Web search**, on by default, lets Claude look up current information like weather, news and scores. Set **Your city** under API key & model for local answers. The page calls the Claude API straight from your browser with your own API key. The key is stored only in that browser and never touches the reader.

Text styling, set from the page and remembered across restarts:

- **Font:** Sans, Serif or Mono
- **Size:** S, M, L, XL or Huge
- **Center:** centers text horizontally and vertically. Huge + Center makes a good sign.
- **Invert:** white text on black

The original `mac-bridge/x4_tmux_bridge.py` still works unchanged. It sends tmux frames to `POST /frame`, which use a fixed 65 × 28 terminal grid.

On the reader itself:

- **Right button:** full refresh, which clears ghosting.
- **Left button:** next text size.

### Getting an API key

Create a key in the Claude Console (console.anthropic.com → API keys), then paste it into **Ask Claude → API key & model**. API use is billed to your Console account. Haiku is the fastest and cheapest model. Web search adds about $0.01 per search. If your organization's admin has turned web search off in the Console, untick **Web search**.

## Setup on a Mac

### 1. Install the tools and get the code

PlatformIO needs Python 3.10–3.14. Homebrew's `platformio` package runs on Python 3.15, which the ESP32 build platform rejects, so install it in a Python 3.13 virtual environment instead:

```sh
brew install esptool python@3.13
python3.13 -m venv ~/.pio-venv && ~/.pio-venv/bin/pip install platformio
alias pio=~/.pio-venv/bin/pio
git clone --recursive https://github.com/harshilshahxyz/xteink-terminal.git
cd xteink-terminal/native-firmware/x4pro-terminal/firmware
```

If you already cloned without `--recursive`, run `git submodule update --init --recursive`.

### 2. Connect the reader and back up its firmware

Plug the reader in with its magnetic cable, then check that a serial port shows up:

```sh
ls /dev/cu.*
```

You need a `/dev/cu.usbmodem…` entry. If you only see `Bluetooth-Incoming-Port` and `debug-console`, the reader isn't in a mode that can be flashed. Put it in **download mode**:

1. Hold the **Left** button. On the X4 Pro this is GPIO0, the ESP32-S3 boot pin.
2. While you hold it, reset the reader: power it on, or unplug and replug the cable if it's off.
3. Let go of the button and run `ls /dev/cu.*` again.

If that still doesn't show a port, use CrossPoint's flash tools at crosspointreader.com. They know how to put the X4 Pro into flashing mode.

Then back up the whole 16 MB flash. This takes a few minutes:

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX read-flash 0 0x1000000 ~/x4pro-backup.bin
```

Keep `~/x4pro-backup.bin` somewhere safe. If `esptool` isn't found, try `esptool.py`. Older versions also spell the commands `read_flash` and `write_flash`.

### 3. Build and flash

```sh
pio run -t upload --upload-port /dev/cu.usbmodemXXXX
```

After the first flash you won't need download mode again. This firmware leaves the USB serial port on, so the reader shows up as `/dev/cu.usbmodem…` while it runs.

### 4. Connect it to Wi-Fi

When the reader boots, its screen says **WiFi setup**. On your phone or Mac, join the Wi-Fi network **X4-Terminal-Setup**, pick your home network on the page that opens, and enter its password. The reader then shows its address, for example `http://192.168.1.150`.

### 5. Type

Open that address in a browser and start typing.

To mirror a terminal instead:

```sh
tmux new -s x4-terminal
# in a second window, from the repo root:
python3 mac-bridge/x4_tmux_bridge.py --x4 http://READER_IP --target x4-terminal: --cols 56 --rows 28
```

## Going back to CrossPoint

To restore exactly what was on the reader before, put it in download mode and run:

```sh
esptool --chip esp32s3 --port /dev/cu.usbmodemXXXX write-flash 0 ~/x4pro-backup.bin
```

You can also flash the latest CrossPoint for the X4 Pro with the web flasher at crosspointreader.com. Your microSD card isn't touched either way.

## HTTP API

| Method | Path | Body | Effect |
|---|---|---|---|
| GET | `/` | | Typing page |
| POST | `/text` | plain text | Word-wraps the text and shows it. Keeps the newest lines if it's too long. |
| POST | `/frame` | `{"cols":56,"rows":["..."],"cursor":[x,y]}` | Terminal frame (the original bridge protocol) |
| POST | `/style` | `{"font":"serif","size":"l","center":true,"invert":false}` | Changes the text style. Send any subset of fields. Saved across restarts. |
| POST | `/refresh` | | Full refresh |
| GET | `/status` | | JSON with the IP, mode, style and detected screen controller |
| GET | `/reset-wifi` | | Clears saved Wi-Fi and reboots into setup |

## Troubleshooting

- **The screen stays blank after flashing.** Open `pio device monitor` and look for the `Display:` line, which names the controller the SDK detected. Open an issue and include that line.
- **Text is faint or has ghosting.** Press Refresh or the Right button for a full refresh. The firmware also does one automatically every 30 updates.
- **The fonts are ASCII only.** Curly quotes, dashes and bullets are swapped for plain ones. Other non-ASCII characters, such as emoji and accented letters, are dropped.
- **Ask Claude says the reader is unreachable or shows a network error.** The Claude tab needs internet on the device running the browser. Writing to the reader only needs the local network.

## Credits

The original firmware and bridge are by [Maddie D. Reese](https://github.com/maddiedreese/xteink-terminal) (MIT). The X4 Pro pinout and screen drivers come from the [FreeInk SDK](https://github.com/Free-Ink/freeink-sdk) (MIT) and its reverse-engineering notes.

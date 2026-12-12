# Media

Images used in the main README:

- `hero.gif`: the reader's screens (typing, sign, tasks, timer, Python), rendered from the real firmware by `make-hero.sh`
- `demo-weather.gif`: Ask Claude with web search
- `demo-christmas.gif`: Ask Claude using today's date
- `screens/notes-save.png`, `notes-saved.png`, `all-notes.png`, `tasks.png`, `timer-presets.png`, `timer.png`, `menu.png`, `menu-edit.png`, `light.png`, `draw.png`: reader screens, rendered from the real firmware by `make-stills.sh` (the drawing is made of pen frames fed through the same code the touchscreen uses)
- `phone-demo.gif`: a clip of bolovaat on an iPhone next to an X4 Pro, with captions that step through what happens: tap the mic, the note appears on the phone, then on the reader. Built by `make-phone-demo.py` from `phone-and-reader.mp4`, a phone video with the sound taken off. It plays at real speed and is held still twice so the captions can be read. The clip shows an earlier version of the app, and the GIF says so. It is 640px wide, so the script runs it through `gifsicle --lossy` to stay under 3 MB.
- `app-store/01-notes.png`, `02-tasks.png`, `03-reader.png`: the app's App Store screenshots (Notes, Tasks, the reader's screen), taken in the iPhone 17 simulator with a real X4 Pro connected. They show version 1.1 and want retaking for 1.2.

Keep GIFs under about 3 MB: 340px wide at 8 fps with a 64-color palette works well. The ffmpeg command is at the bottom of this file.

## Still wanted

| File | What to capture | Tips |
|---|---|---|
| `reader-closeup.jpg` | The X4 Pro showing a few lines of typed text | Use daylight or the front light, shoot straight on, and keep the reader filling most of the frame. About 1200px wide is enough. |
| `typing-page.png` | The browser typing page with some text in it | `Cmd+Shift+4`, then press Space and click the browser window. |
| `reader-tmux.jpg` | The reader mirroring a terminal, for example with `htop` or a shell prompt | Optional. |
| `wifi-setup.jpg` | The reader's "WiFi setup / Join this network" screen | Optional. Helps first-time users. |

## Demo video

The best demo is a single 10–20 second shot: type on the laptop with the reader next to it, so you can watch the words appear on the e-ink screen.

Don't commit the video to the repo, because big files bloat every clone. Upload it through GitHub instead:

1. Open `README.md` on github.com and click the pencil to edit.
2. Drag the `.mp4` (under 10 MB) into the editor where the `MEDIA` comment is.
3. GitHub uploads it and inserts a link that plays inline. Delete the comment and commit.

To shrink a video first:

```sh
ffmpeg -i demo.mov -vf "scale=1280:-2" -c:v libx264 -crf 28 -preset veryfast -an demo.mp4
```

To make a GIF from a clip:

```sh
ffmpeg -i demo.mp4 -vf "fps=8,scale=340:-2:flags=lanczos,split[a][b];[a]palettegen=max_colors=64:stats_mode=diff[p];[b][p]paletteuse=dither=bayer:bayer_scale=5:diff_mode=rectangle" demo.gif
```

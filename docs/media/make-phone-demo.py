#!/usr/bin/env python3
"""Builds docs/media/phone-demo.gif from docs/media/phone-and-reader.mp4.

The clip is a phone video, with the sound taken off: bolovaat on an iPhone
next to an X4 Pro. A finger taps the mic, a sentence is spoken, and the note
appears on the phone and then on the reader. This script puts a caption
strip under the clip and steps through what happens.

The clip plays at real speed. It is held still twice so the captions can be
read: once when the note reaches the phone (marked "Paused"), and on the
last frame. A frame is drawn around the note during each hold. Nothing in
the picture itself is changed.

Needs Pillow and ffmpeg, and gifsicle to keep the file small.
    python3 docs/media/make-phone-demo.py
"""
import glob
import os
import shutil
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'phone-and-reader.mp4')
OUT = os.path.join(HERE, 'phone-demo.gif')

S = 1.0                      # output scale: the clip is 640 x 360, and a larger GIF goes well past 3 MB
SS = 2                       # marks are drawn this much larger, then shrunk, so their edges are smooth
W, PH, BAND = 640, 360, 76   # clip size and caption strip height, in clip pixels
FPS = 10
LOSSY = 50                   # gifsicle --lossy: higher is smaller and rougher

PAPER, INK, GRAPHITE = (241, 228, 220), (58, 50, 46), (107, 93, 84)
CLAY, CLAY_LIGHT, CLAY_DEEP, IDLE = (206, 140, 109), (237, 180, 156), (164, 95, 64), (214, 194, 180)

# When things happen in the clip, and where they are in those two frames.
NOTE_AT = 5.3                    # seconds in: the note is on the phone and not yet on the reader
PAUSE = 2.6                      # how long the clip is held there
END_HOLD = 3.0                   # how long the last frame is held
NOTE = (141, 126, 303, 272)      # the note on the phone, in the frame at NOTE_AT
SCREEN = (272, 166, 507, 297)    # the reader's screen, in the last frame

STEPS = [
    # headline, second line
    ('Tap the mic and talk.', 'bolovaat on an iPhone, next to an Xteink X4 Pro.'),
    ('Your words become a note on the phone.', 'Speech is turned into text on the iPhone itself.'),
    ('The note shows up on the e-ink reader.', 'Over Wi-Fi, about a second later.'),
]
TAG = 'Filmed with an earlier version of the app. It looks different now.'


def font(names, size):
    for name in names:
        try:
            return ImageFont.truetype(name, size)
        except OSError:
            continue
    return ImageFont.load_default()


BOLD = ['/usr/share/fonts/opentype/inter/InterDisplay-Bold.otf', '/System/Library/Fonts/Supplemental/Arial Bold.ttf',
        '/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf']
PLAIN = ['/usr/share/fonts/opentype/inter/Inter-Regular.otf', '/System/Library/Fonts/Supplemental/Arial.ttf',
         '/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf']
MEDIUM = ['/usr/share/fonts/opentype/inter/Inter-Medium.otf'] + PLAIN


def px(v):
    return int(round(v * S))


def ease(t):
    t = max(0.0, min(1.0, t))
    return t * t * (3 - 2 * t)


def pill(d, text, f, right=None, left=None, bars=False):
    """A small paper label on the picture. `bars` puts a pause sign in front of the words."""
    padx, h, y = px(8), px(20), px(9)
    lead = px(13) if bars else 0
    w = d.textlength(text, font=f) + 2 * padx + lead
    x = left if left is not None else right - w
    d.rounded_rectangle([x, y, x + w, y + h], radius=h // 2, fill=PAPER + (238,))
    if bars:
        for i in range(2):
            bx = x + padx + i * px(5)
            d.rectangle([bx, y + px(6), bx + px(2.4), y + h - px(6)], fill=INK)
    d.text((x + padx + lead, y + h / 2), text, font=f, fill=INK, anchor='lm')


def picture(path, paused):
    """One frame of the clip on the paper background, with the labels that sit on the picture."""
    photo = Image.open(path).convert('RGB').resize((px(W), px(PH)), Image.LANCZOS)
    im = Image.new('RGB', (px(W), px(PH + BAND)), PAPER)
    im.paste(photo, (0, 0))
    d = ImageDraw.Draw(im, 'RGBA')
    f = font(MEDIUM, px(11))
    pill(d, TAG, f, left=px(10))           # the note about the older app is there the whole time
    if paused:
        pill(d, 'Paused', f, right=px(W - 10), bars=True)
    return im


def outline(box, color, alpha):
    """A rounded frame around `box`, as a transparent layer drawn at SS times the size."""
    k = S * SS
    layer = Image.new('RGBA', (int(px(W) * SS), int(px(PH) * SS)), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)
    b = [v * k for v in box]
    d.rounded_rectangle(b, radius=9 * k, outline=(40, 30, 26, int(alpha * 0.4)), width=int(3.6 * k))
    d.rounded_rectangle(b, radius=9 * k, outline=color + (int(alpha),), width=int(2.2 * k))
    return layer.resize((px(W), px(PH)), Image.LANCZOS)


def strip(im, step, t):
    d = ImageDraw.Draw(im, 'RGBA')
    top = px(PH)
    cy = top + px(BAND) // 2
    # Which step this is: three beads, the current one in clay.
    for i in range(3):
        cx = px(26 + i * 17)
        if i == step:
            r = px(5.6)
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=CLAY)
            d.ellipse([cx - r * 0.55, cy - r * 0.6, cx - r * 0.05, cy - r * 0.15], fill=CLAY_LIGHT)
        else:
            r = px(4)
            d.ellipse([cx - r, cy - r, cx + r, cy + r], fill=IDLE)
    # The first caption is there from the first frame, which is what shows before the GIF plays.
    alpha = 255 if step == 0 else int(255 * ease((t + 1 / FPS) / 0.3))
    x = px(84)
    d.text((x, top + px(17)), STEPS[step][0], font=font(BOLD, px(22)), fill=INK + (alpha,))
    d.text((x, top + px(47)), STEPS[step][1], font=font(PLAIN, px(13.5)), fill=GRAPHITE + (alpha,))


def timeline(n):
    """Which clip frame, caption and mark each frame of the GIF has: (clip frame, step, seconds into the step, mark)."""
    at = int(round(NOTE_AT * FPS))
    shots = [(k, 0, k / FPS, None) for k in range(at)]
    shots += [(at, 1, i / FPS, ('pause', i / FPS)) for i in range(int(round(PAUSE * FPS)))]
    shots += [(k, 2, (k - at - 1) / FPS, None) for k in range(at + 1, n)]
    played = (n - at - 1) / FPS
    shots += [(n - 1, 2, played + i / FPS, ('end', i / FPS)) for i in range(int(round(END_HOLD * FPS)))]
    return shots


def main():
    tmp = tempfile.mkdtemp()
    # The clip as stills. A light clean-up of the camera noise first, so the GIF is not spent on it.
    subprocess.run(['ffmpeg', '-y', '-loglevel', 'error', '-i', SRC,
                    '-vf', f'fps={FPS},hqdn3d=2:1.5:6:4.5', os.path.join(tmp, 'v%04d.png')], check=True)
    clip = sorted(glob.glob(os.path.join(tmp, 'v*.png')))

    for n, (k, step, t, mark) in enumerate(timeline(len(clip))):
        im = picture(clip[k], paused=bool(mark and mark[0] == 'pause'))
        if mark:
            fade = 255 * ease((mark[1] + 1 / FPS) / 0.3)
            # Clay on the white phone, paper on the dark reader.
            layer = outline(NOTE, CLAY_DEEP, fade) if mark[0] == 'pause' else outline(SCREEN, PAPER, fade)
            im.paste(layer, (0, 0), layer)
        strip(im, step, t)
        im.save(os.path.join(tmp, f'f{n:04d}.png'))
    n += 1

    # One palette for every frame and a fixed dither pattern, so the frames
    # that are held still cost nothing.
    raw = os.path.join(tmp, 'raw.gif')
    subprocess.run([
        'ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(tmp, 'f%04d.png'),
        '-vf', 'split[a][b];[a]palettegen=max_colors=200:stats_mode=full[p];'
               '[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle',
        '-loop', '0', raw], check=True)
    if shutil.which('gifsicle'):
        subprocess.run(['gifsicle', '-O3', f'--lossy={LOSSY}', raw, '-o', OUT], check=True)
    else:
        shutil.copyfile(raw, OUT)
        print('gifsicle is not installed, so the GIF is about twice the size it could be')
    shutil.rmtree(tmp)
    print(OUT, os.path.getsize(OUT) // 1024, 'KB,', n, 'frames,', n / FPS, 'seconds')


if __name__ == '__main__':
    main()

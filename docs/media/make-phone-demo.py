#!/usr/bin/env python3
"""Builds docs/media/phone-demo.gif from docs/media/phone-and-reader.jpg.

The photo is one frame of a phone video: bolovaat on an iPhone next to an
X4 Pro. This script puts a caption strip under it and steps through what
happens when you tap the mic, with a few marks drawn over the photo.
Nothing in the photo itself is changed.

Needs Pillow and ffmpeg.   python3 docs/media/make-phone-demo.py
"""
import math
import os
import shutil
import subprocess
import tempfile

from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(HERE, 'phone-and-reader.jpg')
OUT = os.path.join(HERE, 'phone-demo.gif')

S = 1.5                      # output scale: the photo is 640 x 360
SS = 2                       # marks are drawn this much larger, then shrunk, so their edges are smooth
W, PH, BAND = 640, 360, 76   # photo size and caption strip height, in photo pixels
FPS = 10

PAPER, INK, GRAPHITE = (241, 228, 220), (58, 50, 46), (107, 93, 84)
CLAY, COAL, SAGE = (206, 140, 109), (95, 82, 74), (168, 158, 129)
CLAY_LIGHT, CLAY_DEEP, IDLE = (237, 180, 156), (164, 95, 64), (214, 194, 180)

# Where things are in the photo.
MIC = (232, 287)
NOTE = (166, 110, 310, 264)
SCREEN = (331, 142, 553, 263)

STEPS = [
    # seconds, headline, second line
    (3.2, 'Tap the mic and talk.', 'bolovaat on an iPhone, next to an Xteink X4 Pro.'),
    (3.2, 'Your words become a note on the phone.', 'Speech is turned into text on the iPhone itself.'),
    (4.0, 'The note shows up on the e-ink reader.', 'Over Wi-Fi, a second or two later.'),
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


def base_frame():
    photo = Image.open(SRC).convert('RGB').resize((px(W), px(PH)), Image.LANCZOS)
    im = Image.new('RGB', (px(W), px(PH + BAND)), PAPER)
    im.paste(photo, (0, 0))
    # The note about the older app sits on the photo the whole time.
    d = ImageDraw.Draw(im, 'RGBA')
    f = font(MEDIUM, px(10.5))
    tw = d.textlength(TAG, font=f)
    x, y, padx, h = px(10), px(9), px(8), px(20)
    d.rounded_rectangle([x, y, x + tw + 2 * padx, y + h], radius=h // 2, fill=PAPER + (238,))
    d.text((x + padx, y + h / 2), TAG, font=f, fill=INK, anchor='lm')
    return im


def marks(step, t):
    """Marks over the photo for this moment, as a transparent layer drawn at SS times the size."""
    k = S * SS
    layer = Image.new('RGBA', (int(px(W) * SS), int(px(PH) * SS)), (0, 0, 0, 0))
    d = ImageDraw.Draw(layer)

    def ring(c, r, width, color, alpha):
        box = [(c[0] - r) * k, (c[1] - r) * k, (c[0] + r) * k, (c[1] + r) * k]
        d.ellipse(box, outline=(40, 30, 26, int(alpha * 0.45)), width=int((width + 1.6) * k))
        d.ellipse(box, outline=color + (int(alpha),), width=int(width * k))

    def frame(box, color, alpha):
        b = [v * k for v in box]
        d.rounded_rectangle(b, radius=9 * k, outline=(40, 30, 26, int(alpha * 0.4)), width=int(3.6 * k))
        d.rounded_rectangle(b, radius=9 * k, outline=color + (int(alpha),), width=int(2.2 * k))

    def bead(c, r, color, alpha):
        d.ellipse([(c[0] - r) * k, (c[1] - r) * k, (c[0] + r) * k, (c[1] + r) * k],
                  fill=color + (int(alpha),), outline=(40, 30, 26, int(alpha * 0.5)), width=int(0.8 * k))
        d.ellipse([(c[0] - r * 0.5) * k, (c[1] - r * 0.55) * k, (c[0] - r * 0.05) * k, (c[1] - r * 0.15) * k],
                  fill=(255, 255, 255, int(alpha * 0.7)))

    fade = ease(t / 0.3) * 255
    if step == 0:
        ring(MIC, 27, 2.4, CLAY_DEEP, fade)
        for start in (0.5, 1.7):                     # two ripples from the button
            u = (t - start) / 1.0
            if 0 <= u <= 1:
                ring(MIC, 27 + 34 * ease(u), 2.0, CLAY_DEEP, 255 * (1 - u))
    elif step == 1:
        frame(NOTE, CLAY_DEEP, fade)       # clay on the white phone, paper on the dark reader
    else:
        frame(SCREEN, PAPER, fade)
        # Three beads go from the note to the reader, as on bolovaat.com.
        a, b, c = (238, 186), (338, 78), (442, 198)
        for i, color in enumerate((CLAY, COAL, SAGE)):
            for start in (0.3, 2.0):
                u = (t - start - i * 0.16) / 1.1
                if 0 <= u <= 1:
                    e = ease(u)
                    x = (1 - e) ** 2 * a[0] + 2 * (1 - e) * e * b[0] + e ** 2 * c[0]
                    y = (1 - e) ** 2 * a[1] + 2 * (1 - e) * e * b[1] + e ** 2 * c[1]
                    bead((x, y), 6.5, color, 255 * min(1, 4 * math.sin(math.pi * u)))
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
    alpha = int(255 * ease(t / 0.3))
    x = px(84)
    d.text((x, top + px(17)), STEPS[step][1], font=font(BOLD, px(22)), fill=INK + (alpha,))
    d.text((x, top + px(47)), STEPS[step][2], font=font(PLAIN, px(13.5)), fill=GRAPHITE + (alpha,))


def main():
    base = base_frame()
    tmp = tempfile.mkdtemp()
    n = 0
    for step, (seconds, _, _) in enumerate(STEPS):
        for i in range(int(round(seconds * FPS))):
            t = i / FPS
            im = base.copy()
            layer = marks(step, t)
            im.paste(layer, (0, 0), layer)
            strip(im, step, t)
            im.save(os.path.join(tmp, f'f{n:04d}.png'))
            n += 1
    # One palette for every frame and a fixed dither pattern, so the parts of
    # the photo that don't change cost nothing after the first frame.
    subprocess.run([
        'ffmpeg', '-y', '-loglevel', 'error', '-framerate', str(FPS), '-i', os.path.join(tmp, 'f%04d.png'),
        '-vf', 'split[a][b];[a]palettegen=max_colors=200:stats_mode=full[p];'
               '[b][p]paletteuse=dither=bayer:bayer_scale=4:diff_mode=rectangle',
        '-loop', '0', OUT], check=True)
    shutil.rmtree(tmp)
    print(OUT, os.path.getsize(OUT) // 1024, 'KB,', n, 'frames')


if __name__ == '__main__':
    main()

"""Assemble original Afterglow scenery directly into Amiga low-res bitplanes.

The artwork is defined in screen pixels and RGB4 pen numbers. Build once on
the host so the 68000 only expands the three short streams into the display.
No source images, additional packages, or runtime file reads are needed.
"""
from math import isqrt
from random import Random

from packed_catalog import compress_block, decompress_block

NIGHT, SKY, VIOLET, LILAC, AQUA, PINK, WHITE, PEACH = range(8)
WIDTH = 320
BANNER_HEIGHT, BANNER_HORIZON = 80, 60


class Scene:
    def __init__(self, height):
        self.rows = [bytearray(WIDTH) for _ in range(height)]

    def dot(self, x, y, colour):
        if 0 <= x < WIDTH and 0 <= y < len(self.rows):
            self.rows[y][x] = colour

    def span(self, x, y, width, colour):
        if 0 <= y < len(self.rows):
            a, b = max(x, 0), min(x + width, WIDTH)
            if a < b:
                self.rows[y][a:b] = bytes([colour]) * (b - a)

    def line(self, a, b, colour):
        x, y = a
        dx, dy = b[0] - x, b[1] - y
        steps = max(abs(dx), abs(dy), 1)
        for i in range(steps + 1):
            self.dot(x + round(dx * i / steps), y + round(dy * i / steps), colour)

    def glint(self, x, y, size):
        self.line((x-size, y), (x+size, y), LILAC)
        self.line((x, y-size-1), (x, y+size+1), LILAC)
        self.span(x-1, y, 3, WHITE)
        self.dot(x, y-1, WHITE)
        self.dot(x, y+1, WHITE)

    def palm(self, x, y, height, lean):
        # Curved tapering trunk, arched branches and separate drooping leaves.
        for i in range(height):
            bend = lean * i * (2 * height - i) // (height * height)
            w = 1 + (height - i) // 14
            self.span(x + bend - w // 2, y - i, w, NIGHT)
        x += lean
        y -= height
        for distance, lift, drop in [(-27, 16, 5), (21, 17, 3), (-15, 21, -6),
                                     (14, 24, -9), (-21, 5, 14), (19, 7, 15),
                                     (-7, 1, 16), (8, 8, 18)]:
            dx = round(distance * height / 48)
            n = abs(dx)
            for i in range(n + 1):
                u = i / n
                px = x + (i if dx > 0 else -i)
                py = y + round((drop*u*u - 2*lift*u*(1-u)) * height / 48)
                self.span(px, py, 1, NIGHT)
                if i < n-1:
                    length = round((1-u)*height / 10) + (i % 3)
                    self.line((px, py), (px + (2 if dx > 0 else -2), py+length), NIGHT)

    def logo(self, left, top, height, *, banner=False):
        # The three slanted letters are cut from a 128 by 28 stencil.
        # A two-line break in the reflection gives the letters a chrome edge.
        face = set()
        for v in range(height):
            row = v * 28 // height
            slope = (height - v) * 3 // 8
            for u in range(128 * height // 28):
                col = u * 28 // height
                a = (row >= max(0, 6-col, col-27) and
                     (col < 9 or 24 <= col < 34 or col < 34 and (row < 7 or 13 <= row < 19)))
                ell = (45 <= col < 54 or 54 <= col < 75 and row >= 21)
                eff = (86 <= col < 95 or 95 <= col < 119 and row < 7
                       or 95 <= col < 113 and 11 <= row < 18)
                point = row >= 21 and (36 <= col < 43 or 77 <= col < 84 or 112 <= col < 119)
                if a or ell or eff or point:
                    face.add((left+u+slope, top+v))
        # Outline, coloured extrusion, then hard-edged specular highlights.
        for x, y in face:
            for d in range(-1, 5):
                self.span(x-1, y+d, 4, NIGHT)
        for x, y in face:
            self.dot(x+1, y+3, VIOLET)
        for x, y in face:
            row = (y-top) * 28 // height
            colour = (WHITE if row < 4 else AQUA if row < 10 else LILAC if row < 12
                      else VIOLET if row < 14 else NIGHT if row == 14 else PINK
                      if row < 19 else PEACH if row < 23 else WHITE)
            if (x, y-1) not in face or (x-1, y) not in face:
                colour = WHITE
            elif (x, y+1) not in face or (x+1, y) not in face:
                colour = LILAC
            # The banner reserves pen 3 for the stars. Keep the edges of
            # the logo steady when that pen dims or flashes on nearby lines.
            self.dot(x, y, AQUA if banner and colour == LILAC else colour)
        self.glint(left + height//2, top, 3)
        self.glint(left + 4*height, top + height*3//5, 2)

    def plane(self, bit):
        data = bytearray()
        for row in self.rows:
            for x in range(0, WIDTH, 8):
                byte = 0
                for pen in row[x:x+8]:
                    byte = byte * 2 + ((pen >> bit) & 1)
                data.append(byte)
        return bytes(data)


def coastline(large):
    rng = Random(68000)
    scene = Scene(160 if large else BANNER_HEIGHT)
    sun, horizon, radius = (160, 105, 47) if large else (236, BANNER_HORIZON, 27)
    for y in range(horizon):
        if large or y >= 4:
            scene.span(0, y, WIDTH, SKY)
    if large:
        for _ in range(96):
            scene.dot(rng.randrange(WIDTH), rng.randrange(horizon*2//3), rng.choice([LILAC, WHITE, AQUA]))
        for x, y in [(44, 27), (258, 37), (211, 13)]:
            scene.glint(x, y, 1)
    else:
        # Five eight-line star bands share one pen. Leave a few points of
        # steady light so the sky never flashes all at once.
        for _ in range(82):
            scene.dot(rng.randrange(WIDTH), rng.randrange(4, 43),
                      rng.choice([LILAC, LILAC, LILAC, WHITE, AQUA]))
        for x, y in [(79, 7), (185, 8), (274, 15), (200, 23), (10, 31), (177, 38)]:
            size = 2 if x in (185, 274, 200) else 1
            scene.span(x-size, y, size*2+1, LILAC)
            scene.line((x, y-size-1), (x, y+size+1), LILAC)
    # A striped solar disc. The splash uses pen 7 for animated Copper colour.
    for y in range(2*radius):
        h = isqrt(radius*radius - (y-radius)**2)
        band = y*46//(radius*2)
        if band in (15, 20, 25, 29, 30, 34, 35, 38, 39, 42, 43, 45):
            continue
        scene.span(sun-h, horizon-2*radius+y+2, 2*h+1, PEACH)
    # Two jagged ridges with a rim of light on the sun-facing slopes.
    for level in range(2):
        x, last = 0, horizon-6
        while x < WIDTH:
            run = rng.randint(8, 22)
            amplitude = min(abs(sun-x)//4, 14 if not large else 26)
            rise = rng.randint(1, max(2, amplitude)) + (4 if not level else 0)
            peak = horizon-rise
            for i in range(run):
                y = last + (peak-last)*i//run + rng.choice([0, 0, 0, 1])
                scene.line((x+i, y), (x+i, horizon), VIOLET if not level else NIGHT)
                if (sun-x)*(peak-last) > 0 and rng.randrange(4):
                    scene.span(x+i, y, 1, PINK if not level else SKY)
            last, x = peak, x+run
    # Narrow horizontal reflections get longer towards the foreground.
    for y in range(horizon, len(scene.rows)):
        distance = y-horizon
        scene.span(0, y, WIDTH, SKY if distance < 8 else NIGHT)
        if not distance:
            scene.span(0, y, WIDTH, PINK)
        for _ in range(10):
            scene.span(rng.randrange(WIDTH), y, rng.randint(2, 12), rng.choice([VIOLET, NIGHT]))
        if distance < (31 if large else 18):
            half = max(4, radius-distance//2)
            scene.span(sun+rng.randint(-half, 0), y, rng.randint(4, half),
                       rng.choice([PINK, PEACH, VIOLET]) if large else PEACH)
            if not large and distance % 3:
                scene.span(sun+rng.randint(-half, half), y, rng.randint(2, 8), PEACH)
    if large:
        for x in range(-400, 800, 54):
            scene.line((sun + (x-sun)//6, 124), (x, 159), VIOLET)
        for y in [124, 127, 132, 140, 153]:
            scene.span(0, y, WIDTH, VIOLET)
        for palm in [(10, 123, 80, 19), (44, 117, 41, -6),
                     (308, 122, 76, -17), (275, 117, 39, 5)]:
            scene.palm(*palm)
        scene.logo(54, 51, 45)
    else:
        scene.palm(306, 74, 51, -14)
        scene.palm(272, 68, 30, 6)
        scene.palm(183, 65, 29, 7)
        # Clear a pocket for the compact tagline under the wordmark.
        for y in range(55, BANNER_HEIGHT):
            scene.span(0, y, 165-(y-55)//2, NIGHT)
        scene.logo(12, 15, 35, banner=True)
    return scene


def generate(path):
    lines = ['/* Generated by tools/afterglow.py. One LZ4 block per plane. */']
    lines.append(f'enum {{ BANNER_HORIZON = {BANNER_HORIZON} }};')
    lines.append(f'_Static_assert(ALF_BANNER_HEIGHT == {BANNER_HEIGHT}, "banner height mismatch");')
    for name, large in [('banner', False), ('sunset', True)]:
        scene = coastline(large)
        for bit in range(3):
            raw = scene.plane(bit)
            packed = compress_block(raw)
            if decompress_block(packed, len(raw)) != raw:
                raise ValueError('invalid landscape plane')
            lines.append(f'static const UBYTE {name}{bit}[] = {{')
            lines.extend('    ' + ','.join(map(str, packed[at:at+32])) + ','
                         for at in range(0, len(packed), 32))
            lines.append('};')
        lines.append(f'static const struct landscape {name} = {{')
        lines.append(f'    {len(scene.rows)}, {{{name}0, {name}1, {name}2}},')
        lines.append(f'    {{sizeof({name}0), sizeof({name}1), sizeof({name}2)}}')
        lines.append('};')
    path.write_text('\n'.join(lines) + '\n', encoding='ascii')

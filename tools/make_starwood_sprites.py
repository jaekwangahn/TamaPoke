#!/usr/bin/env python3
"""Pack original Starwood companions as the game's indexed TPK2 sprites."""
import argparse
from pathlib import Path
import struct

from PIL import Image, ImageDraw

SIZE = 40
INK = (46, 37, 56)
WHITE = (255, 248, 228)
CHEEK = (245, 154, 156)
PALETTES = (
    ((248, 188, 82), (254, 220, 125), (229, 129, 78)),
    ((145, 160, 228), (206, 222, 250), (99, 112, 172)),
    ((111, 169, 114), (191, 219, 126), (78, 129, 99)),
)

SUSHI_PALETTES = (
    ((114, 220, 202), (194, 252, 229), (63, 140, 163)),
    ((244, 173, 204), (255, 225, 235), (162, 89, 139)),
    ((182, 150, 246), (233, 213, 255), (110, 87, 172)),
)
SALMON = (245, 109, 95)
EGG = (254, 198, 78)
NORI = (49, 73, 65)
CUCUMBER = (133, 204, 111)


def draw_sushi(draw, kind, top, bottom):
    if kind == 0:  # Salmon nigiri across Starbud's back.
        draw.rounded_rectangle((21, top+1, 38, top+13), 4, fill=WHITE, outline=INK)
        draw.rounded_rectangle((21, top-2, 38, top+8), 4, fill=SALMON, outline=INK)
        for x in (25, 30, 35):
            draw.line((x, top, x-2, top+5), fill=WHITE)
    elif kind == 1:  # A tamago sash around Moonpuff.
        draw.rounded_rectangle((23, top+3, 38, top+17), 3, fill=WHITE, outline=INK)
        draw.rounded_rectangle((23, top+1, 38, top+11), 3, fill=EGG, outline=INK)
        draw.rectangle((30, top+1, 33, top+15), fill=NORI, outline=INK)
    else:  # Mossbell rides in a cucumber maki ring.
        draw.ellipse((4, bottom-9, 36, bottom+4), fill=NORI, outline=INK)
        draw.ellipse((5, bottom-11, 35, bottom), fill=WHITE, outline=INK)
        for x in (8, 28):
            draw.ellipse((x, bottom-9, x+4, bottom-5), fill=CUCUMBER, outline=INK)


def frame(kind, action, step, shiny=False):
    image = Image.new("RGBA", (SIZE, SIZE))
    draw = ImageDraw.Draw(image)
    body, light, accent = (SUSHI_PALETTES if shiny else PALETTES)[kind]
    walking = action in (1, 2)
    sleeping = action == 3
    offset = -3 if action == 8 and step == 1 else -1 if step % 2 else 0
    top = 19 + (step % 2 if shiny else 0) if sleeping else 12 + offset
    bottom = 33 if sleeping else 31 + offset

    def oval(box, fill):
        draw.ellipse(box, fill=fill, outline=INK, width=1)

    if kind == 0:
        draw.polygon([(26, 19), (33, 13), (38, 14), (35, 23), (28, 28)], fill=accent, outline=INK)
        draw.polygon([(12, top + 4), (9, top - 5), (16, top - 4), (21, top - 9),
                      (24, top - 2), (30, top), (25, top + 6)], fill=light, outline=INK)
    elif kind == 1:
        for x, y in ((9, 20), (12, 15), (26, 14), (30, 20)):
            oval((x - 5, y + offset, x + 6, y + 10 + offset), light)
        draw.arc((16, top - 7, 26, top + 3), 45, 270, fill=accent, width=2)
    else:
        draw.polygon([(19, top + 6), (10, top - 2), (8, top - 7), (16, top - 5),
                      (20, top), (24, top - 6), (32, top - 7), (29, top),
                      (22, top + 7)], fill=light, outline=INK)
        oval((25, bottom - 8, 33, bottom), accent)

    if shiny:
        draw_sushi(draw, kind, top, bottom)
    oval((8, top, 31, bottom), body)
    draw.ellipse((12, top + 3, 25, top + 11), fill=light)
    left, right = (11, 24) if walking and step % 2 else (13, 22)
    if not sleeping:
        oval((left, bottom - 2, left + 5, 35 + offset), accent)
        oval((right, bottom - 2, right + 5, 35 + offset), accent)
    face = top + 11
    look = -2 if action == 1 else 2 if action == 2 else 0
    for x in (15 + look, 23 + look):
        if sleeping or (action == 0 and step == 2):
            draw.line((x - 1, face, x + 1, face), fill=INK)
        else:
            draw.ellipse((x - 1, face - 2, x + 1, face + 1), fill=INK)
            draw.point((x, face - 1), fill=WHITE)
    for x in (12 + look, 26 + look):
        draw.ellipse((x - 1, face + 2, x + 1, face + 3), fill=CHEEK)
    if action == 4:
        draw.ellipse((18, face + 2, 20, face + 4), fill=INK)
    else:
        draw.arc((17 + look, face, 21 + look, face + 4), 10, 170, fill=INK)
    return image


def pack(kind, shiny=False):
    palette = (SUSHI_PALETTES if shiny else PALETTES)[kind]
    colors = (INK, WHITE, CHEEK, *palette)
    if shiny:
        colors += (SALMON, EGG, NORI, CUCUMBER)
    indices = {color: i for i, color in enumerate(colors)}
    actions = {
        0: (490, 380, 130, 490), 1: (170, 170, 170, 170), 2: (170, 170, 170, 170),
        3: (650, 650), 4: (210, 210, 210), 7: (240, 240), 8: (145, 210, 145),
        10: (500, 500), 11: (500, 500),
    }
    data = bytearray(struct.pack("<4sBH", b"TPK2", len(actions), len(colors)))
    for r, g, b in colors:
        data.extend(struct.pack("<H", (r >> 3) << 11 | (g >> 2) << 5 | (b >> 3)))
    for action, timings in actions.items():
        data.extend(struct.pack("<BBBB", action, SIZE, SIZE, len(timings)))
        data.extend(struct.pack(f"<{len(timings)}H", *timings))
        for step in range(len(timings)):
            pixels = frame(kind, action, step, shiny).getdata()
            data.extend(indices[pixel[:3]] if pixel[3] else 0xFF for pixel in pixels)
    return data


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--restore-original", action="store_true",
                        help="replace standard GIF skins with the original procedural sprites")
    args = parser.parse_args()
    output = Path(__file__).parent / "sdcard" / "mons"
    for kind in range(len(PALETTES)):
        standard = output / f"p{1027 + kind}.bin"
        if args.restore_original or not standard.exists():
            standard.write_bytes(pack(kind))
        (output / f"ps{1027 + kind}.bin").write_bytes(pack(kind, shiny=True))

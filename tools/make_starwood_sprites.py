#!/usr/bin/env python3
"""Pack original Starwood companions as the game's indexed TPK2 sprites."""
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


def frame(kind, action, step):
    image = Image.new("RGBA", (SIZE, SIZE))
    draw = ImageDraw.Draw(image)
    body, light, accent = PALETTES[kind]
    walking = action in (1, 2)
    sleeping = action == 3
    offset = -3 if action == 8 and step == 1 else -1 if step % 2 else 0
    top = 19 if sleeping else 12 + offset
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


def pack(kind):
    colors = (INK, WHITE, CHEEK, *PALETTES[kind])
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
            pixels = frame(kind, action, step).getdata()
            data.extend(indices[pixel[:3]] if pixel[3] else 0xFF for pixel in pixels)
    return data


if __name__ == "__main__":
    output = Path(__file__).parent / "sdcard" / "mons"
    for kind in range(len(PALETTES)):
        (output / f"p{1027 + kind}.bin").write_bytes(pack(kind))

#!/usr/bin/env python3
"""Draws our own lettering for the title screen, ULTRA and ONLINE, and writes it to src/menu/title_art.h.

    python scripts/title_name.py Anton-Regular.ttf [--preview folder]

The letters come from the open font Anton (SIL Open Font License 1.1, see third_party/README.md), which isn't in this repository:
https://github.com/googlefonts/AntonFont. Everything else on them (plate, fire, steel) is drawn here from numbers. Nothing of the game's
is read or written: its logo and its words "Fight for the Future" are taken from the player's own file as the game starts
(src/menu/title_name.cpp). The header also has the table that says where everything goes, so another look is one run of this script.

Needs numpy, scipy and pillow. All places below are dots of a 2560 by 1440 screen, as the looks were drawn; the header has them in
twips (20 for one of the game's 1280 by 720 units) inside the Flash clips that hold them.
"""
import argparse
import base64
import struct
import sys
import zlib
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont
from scipy import ndimage as nd

CENTRE = 1281                    # where the player's eye has the middle: the logo's oval, not the screen's 1280
LOGO_CLIP = (640.3, 342.4)       # where the game puts the logo's clip, in units
PLATE_CLIP = (640.3, 509.9)      # and the small plate under it, once it has slid down
LOGO_TEXELS = (1024, 512)        # the logo's picture, shown as 583 by 289 units
LOGO_UNITS = (583, 289)
WORDS_ROWS = (79, 120)           # the rows of the game's 512 by 128 picture that hold "Fight for the Future"
WORDS_INK = (84, 456)            # the first and last+1 column of those words' bright letters, measured on the player's picture
LOGO_FNV, WORDS_FNV = 0xA878774CC4A4E7A9, 0x1793F20D07171AF6  # menu::Fnv() of the two pictures the numbers here were measured on
START_SHIFT = -10                # "Press START button" stood 10 units right of the middle
HIDDEN = 16                      # how far inside the oval's rim the logo surely covers what is under it, in dots of the 2560 screen
DOTS = 3                         # dots of our pictures for one unit: as many as a 4K screen has


def mask(font, text, track, pad=90):
    """The letters in white on black, `track` dots apart."""
    width = sum(font.getlength(c) + track for c in text)
    box = font.getbbox(text)
    picture = Image.new("L", (int(width) + 2 * pad, box[3] - box[1] + 2 * pad), 0)
    draw, x = ImageDraw.Draw(picture), pad
    for c in text:
        draw.text((x, pad - box[1]), c, font=font, fill=255)
        x += font.getlength(c) + track
    return np.asarray(picture) / 255.0


def ink(m, limit=0.5):
    """Left, right, top and bottom of what is drawn."""
    x, y = np.where((m > limit).any(0))[0], np.where((m > limit).any(1))[0]
    return x[0], x[-1] + 1, y[0], y[-1] + 1


def grow(m, r):
    return np.clip(r + 0.5 - nd.distance_transform_edt(m < 0.5), 0, 1)


def lay(to, rgb, a):
    """Paints `rgb` over the picture `to` as far as `a` says."""
    a = np.clip(a, 0, 1)[..., None]
    under = to[..., 3:]
    out = a + under * (1 - a)
    to[..., :3] = np.where(out > 1e-4, (rgb * a + to[..., :3] * under * (1 - a)) / np.maximum(out, 1e-4), 0)
    to[..., 3:] = out


def ramp(h, stops):
    """Colours from top to bottom."""
    y = np.linspace(0, 1, h)
    return np.stack([np.interp(y, [s[0] for s in stops], [s[1][k] for s in stops]) for k in range(3)], -1)[:, None] / 255.0


def noise(shape, seed, sigma):
    n = nd.gaussian_filter(np.random.default_rng(seed).standard_normal(shape), sigma)
    return n / n.std()


def crown(font, oval, half=226, high=142, letters=103, seed=5, fine=2):
    """ULTRA on a plate with a rim and fire, bent to sit on an oval with the half axes `oval`. Gives the picture, `fine` times
    as fine as the screen, and how far down in it the oval's top is."""
    W, H = int(2 * half + 160) * fine, int(high + 150) * fine
    cx, base = W / 2, H - 60 * fine
    yy, xx = np.mgrid[0:H, 0:W].astype(float)
    X, Y = (xx - cx) / fine, (base - yy) / fine   # Y: how far above the oval's rim
    side = half - 0.06 * Y                        # the sides lean in a little

    def inside(e):  # how far inside the plate's edge, with round corners at the top
        l, r, t = (X + side) - e, (side - X) - e, (high - Y) - e
        d, R = np.minimum(np.minimum(l, r), t), 40 - e
        for v in (l, r):
            corner = (v < R) & (t < R)
            d = np.where(corner, R - np.hypot(R - v, R - t), d)
        return d

    D = np.where(Y < -40, -1, inside(0))
    L = np.zeros((H, W, 4))
    cover = lambda d: np.clip(d * fine + 0.5, 0, 1)
    lay(L, np.zeros(3), nd.gaussian_filter(cover(D + 10), 7 * fine) * 0.95)
    rim = ramp(H, [(0, (255, 236, 60)), (0.42, (255, 206, 10)), (0.75, (255, 128, 0)), (1, (255, 96, 0))])
    lay(L, np.broadcast_to(rim, (H, W, 3)), cover(D))
    lay(L, np.zeros(3), cover(D - 6.5))
    m0 = mask(font, "ULTRA", 15)
    x0, x1, y0, y1 = ink(m0)
    s = letters * fine / (y1 - y0)
    word = Image.fromarray((m0 * 255).astype(np.uint8)).crop((x0, y0, x1, y1))
    word = np.asarray(word.resize((int((x1 - x0) * s * 1.27), int((y1 - y0) * s)), Image.LANCZOS)) / 255.0
    m = np.zeros((H, W))
    top, left = int(base - (20 + letters) * fine), int(round(cx - word.shape[1] / 2))
    m[top:top + word.shape[0], left:left + word.shape[1]] = word
    d = nd.distance_transform_edt(m < 0.5) / fine
    n, n2 = noise((H, W), seed, (3.2 * fine, 3.2 * fine)), noise((H, W), seed + 4, (7 * fine, 2 * fine))
    far = np.maximum(d * np.clip(1 + 0.24 * n + 0.16 * n2, 0.45, 2), 0)  # fire: yellow at the letters, then orange, red, black
    heat = np.exp(-(far / 15.0) ** 1.6)
    shades = ((0, 0, 0), (120, 4, 0), (232, 44, 0), (255, 150, 8), (255, 232, 70))
    colour = np.stack([np.interp(heat, [0, 0.12, 0.45, 0.8, 1], [c[k] for c in shades]) for k in range(3)], -1) / 255.0
    lay(L, colour, np.clip(heat * 3.2, 0, 1) * cover(D - 10))
    lay(L, np.zeros(3), m)
    within = nd.distance_transform_edt(m > 0.5) / fine
    lay(L, np.broadcast_to(np.array([190, 20, 0]) / 255.0, (H, W, 3)), np.exp(-(within / 1.7) ** 2) * (m > 0.5) * 0.6)
    # Onto the curve: every column slides down by what the oval falls away there.
    u = np.clip((xx - cx) / fine / oval[0], -0.999, 0.999)
    fall = oval[1] * (1 - np.sqrt(1 - u * u)) * fine
    more = int(fall[0].max()) + 1
    bent, flat = np.zeros((H + more, W, 4)), L.copy()
    flat[..., :3] *= flat[..., 3:]
    rows, columns = np.mgrid[0:H + more, 0:W].astype(float)
    for k in range(4):
        bent[..., k] = nd.map_coordinates(flat[..., k], [rows - fall[0][None, :], columns], order=1, cval=0)
    bent[..., :3] = np.where(bent[..., 3:] > 1e-3, bent[..., :3] / np.maximum(bent[..., 3:], 1e-3), 0)
    # What the logo hides anyway is cut away, a little inside its rim: the logo fades in, and the plate would show through it.
    inner = (oval[0] - HIDDEN, oval[1] - HIDDEN)
    out = np.hypot((columns - cx) / fine / inner[0], (rows - base - oval[1] * fine) / fine / inner[1]) - 1
    bent[..., 3] *= np.clip(out * inner[1] / 3 + 0.5, 0, 1)
    return np.clip(bent, 0, 1), base


def steel(font, text, width, height, track=16, fine=2):
    """Letters of brushed steel with a red edge, `width` by `height` dots. Gives the picture, `fine` times as fine as the screen,
    and the room around the letters in screen dots."""
    m0 = mask(font, text, track)
    x0, x1, y0, y1 = ink(m0)
    w, h, room = width * fine, height * fine, 30 * fine
    word = Image.fromarray((m0 * 255).astype(np.uint8)).crop((x0, y0, x1, y1)).resize((w, h), Image.LANCZOS)
    m = np.pad(np.asarray(word) / 255.0, room)
    H, W = m.shape
    k = height / 96 * fine
    L = np.zeros((H, W, 4))
    lay(L, np.zeros(3), nd.gaussian_filter(grow(m, 9 * k), 4 * k) * 0.9)
    drop = np.zeros_like(m)
    for i in range(int(5 * k) + 1):
        drop = np.maximum(drop, np.roll(grow(m, 2.6 * k), i, 0))
    lay(L, np.broadcast_to(ramp(H, [(0, (196, 20, 16)), (0.5, (170, 12, 12)), (1, (96, 4, 6))]), (H, W, 3)), drop)
    lay(L, np.array([20, 2, 4]) / 255.0, grow(m, 1.1 * k))
    e = nd.gaussian_filter(np.minimum(nd.distance_transform_edt(m > 0.5), 4.2 * k), 0.8 * k)
    light = np.clip((nd.sobel(e, 0) * 0.9 + nd.sobel(e, 1) * 0.45) / 7, -1, 1)
    y = np.clip((np.arange(H) - room) / h, 0, 1)
    shades = ((255, 255, 255), (236, 238, 242), (196, 200, 208), (138, 142, 152))
    colour = np.stack([np.interp(y, [0, 0.40, 0.52, 1], [c[k2] for c in shades]) for k2 in range(3)], -1)[:, None] / 255.0
    lay(L, np.clip(np.broadcast_to(colour, (H, W, 3)) + light[..., None] * 0.30, 0, 1), m)
    return np.clip(L, 0, 1), room // fine


# ---- The look: its pictures with their place on the 2560 screen, and the numbers for the game's own parts. ----

def words_place(k, y):
    """Where the game's "Fight for the Future" goes: the left of its picture's first column, the top of its first row kept."""
    return round(CENTRE - (WORDS_INK[0] + WORDS_INK[1]) / 2 * k), y, k


def look_crown(font_file):
    """ULTRA as a crown behind the logo, on the top of its oval; ONLINE in steel, as wide as the words under it."""
    scale, middle = 0.84, 742
    K = LOGO_UNITS[0] * 2 / LOGO_TEXELS[0] * scale           # dots of the screen for one of the logo's
    oval_y, oval = middle + (254 - 256) * K, (402 * K, 238 * K)
    font = ImageFont.truetype(font_file, 420)
    fine = 2
    name, base = crown(font, oval, fine=fine)
    width = name.shape[1] // fine
    name_at = (round(CENTRE - width / 2), round(oval_y - oval[1] - base / fine + 4))
    words = words_place(1.2, 1092)
    across = round((WORDS_INK[1] - WORDS_INK[0]) * 1.2)
    online, room = steel(font, "ONLINE", across, 92, fine=fine)
    return dict(logo=(scale, CENTRE, middle), name=(name, name_at, fine), behind=True,
                online=(online, (round(CENTRE - across / 2) - room, 985 - room), fine), words=words)


# ---- Packing: the game's pictures are DXT5 in a DDS file, and a zip keeps them deflated. ----

def fitted(picture, at, fine):
    """Cuts away what's empty and makes it DOTS per unit. Gives the dots, and the left and top in units."""
    a = picture[..., 3] > 1.5 / 255
    x, y = np.where(a.any(0))[0], np.where(a.any(1))[0]
    x0, x1, y0, y1 = x[0], x[-1] + 1, y[0], y[-1] + 1
    cut = np.round(picture[y0:y1, x0:x1] * 255).astype(np.uint8)
    per_unit = 2 * fine                                         # the picture's dots for one unit: the screen has 2
    size = (max(4, round((x1 - x0) * DOTS / per_unit)), max(4, round((y1 - y0) * DOTS / per_unit)))
    ready = Image.fromarray(cut, "RGBA").convert("RGBa").resize(size, Image.LANCZOS).convert("RGBA")  # RGBa: no dark fringe
    return np.asarray(ready), (at[0] / 2 + x0 / per_unit, at[1] / 2 + y0 / per_unit), (x1 - x0) / per_unit / size[0]


def power_of_two(n):
    return 1 << (n - 1).bit_length()


def dxt5(rgba):
    """DXT5 squares for a picture whose sides are multiples of 4."""
    h, w = rgba.shape[:2]
    blocks = rgba.reshape(h // 4, 4, w // 4, 4, 4).transpose(0, 2, 1, 3, 4).reshape(-1, 16, 4).astype(np.float64)
    colour, alpha = blocks[..., :3], blocks[..., 3]
    weight = np.maximum(alpha, 1)[..., None]                     # what can't be seen mustn't pull the colours
    mean = (colour * weight).sum(1, keepdims=True) / weight.sum(1, keepdims=True)
    off = (colour - mean) * np.sqrt(weight / 255)
    spread = np.einsum("nij,nik->njk", off, off)
    axis = np.ones((len(blocks), 3)) / np.sqrt(3)
    for _ in range(8):                                           # the direction in which the colours differ most
        axis = np.einsum("njk,nk->nj", spread, axis)
        axis /= np.maximum(np.linalg.norm(axis, axis=1, keepdims=True), 1e-9)
    along = np.einsum("nij,nj->ni", colour - mean, axis)
    seen = alpha > 0
    low = np.where(seen, along, np.inf).min(1)
    high = np.where(seen, along, -np.inf).max(1)
    low, high = np.where(np.isfinite(low), low, 0), np.where(np.isfinite(high), high, 0)

    def ends(a, b):  # as 5, 6 and 5 bits, and what the game makes of those
        packed = []
        for e in (a, b):
            c = np.clip(mean[:, 0] + e[:, None] * axis, 0, 255)
            packed.append(np.stack([np.round(c[:, 0] * 31 / 255), np.round(c[:, 1] * 63 / 255), np.round(c[:, 2] * 31 / 255)], 1))
        return packed

    def four(c0, c1):
        wide = [np.stack([c[:, 0] * 255 / 31, c[:, 1] * 255 / 63, c[:, 2] * 255 / 31], 1) for c in (c0, c1)]
        return np.stack([wide[0], wide[1], (2 * wide[0] + wide[1]) / 3, (wide[0] + 2 * wide[1]) / 3], 1)

    c0, c1 = ends(high, low)
    for _ in range(2):  # the ends that suit the dots' choices best, then choose again
        palette = four(c0, c1)
        pick = ((colour[:, :, None] - palette[:, None]) ** 2).sum(-1).argmin(-1)
        share = np.array([1, 0, 2 / 3, 1 / 3])[pick]
        wa = (weight[..., 0] * share * share).sum(1)
        wb = (weight[..., 0] * (1 - share) ** 2).sum(1)
        wab = (weight[..., 0] * share * (1 - share)).sum(1)
        ra = (weight * share[..., None] * colour).sum(1)
        rb = (weight * (1 - share)[..., None] * colour).sum(1)
        det = wa * wb - wab * wab
        good = np.abs(det) > 1e-6
        safe = np.where(good, det, 1)[:, None]
        a = np.clip((ra * wb[:, None] - rb * wab[:, None]) / safe, 0, 255)
        b = np.clip((rb * wa[:, None] - ra * wab[:, None]) / safe, 0, 255)
        to565 = lambda c: np.stack([np.round(c[:, 0] * 31 / 255), np.round(c[:, 1] * 63 / 255), np.round(c[:, 2] * 31 / 255)], 1)
        n0, n1 = to565(a), to565(b)
        before = (weight[..., 0] * ((colour - np.take_along_axis(palette, pick[..., None], 1)) ** 2).sum(-1)).sum(1)
        trial = four(n0, n1)
        after = (weight[..., 0] * ((colour[:, :, None] - trial[:, None]) ** 2).sum(-1).min(-1)).sum(1)
        better = good & (after < before)
        c0, c1 = np.where(better[:, None], n0, c0), np.where(better[:, None], n1, c1)
    palette = four(c0, c1)
    pick = ((colour[:, :, None] - palette[:, None]) ** 2).sum(-1).argmin(-1)
    pack = lambda c: (c[:, 0].astype(np.uint32) << 11) | (c[:, 1].astype(np.uint32) << 5) | c[:, 2].astype(np.uint32)
    p0, p1 = pack(c0), pack(c1)
    bits = (pick.astype(np.uint32) << (2 * np.arange(16, dtype=np.uint32))).sum(1).astype(np.uint32)

    # See-through: eight steps between the block's most and least, or six steps with nothing and all as two more.
    top, bottom = alpha.max(1), alpha.min(1)
    eight = np.stack([top, bottom] + [((7 - i) * top + i * bottom) / 7 for i in range(1, 7)], 1)
    between = (alpha > 0) & (alpha < 255)
    least, most = np.where(between, alpha, 255).min(1), np.where(between, alpha, 0).max(1)
    least, most = np.where(between.any(1), least, 0), np.where(between.any(1), most, 255)
    six = np.stack([least, most] + [((5 - i) * least + i * most) / 5 for i in range(1, 5)] + [np.zeros_like(top), np.full_like(top, 255)], 1)
    six[:, :6] = np.round(six[:, :6])
    eight = np.round(eight)
    choice8 = np.abs(alpha[:, :, None] - eight[:, None]).argmin(-1)
    choice6 = np.abs(alpha[:, :, None] - six[:, None]).argmin(-1)
    error8 = ((alpha - np.take_along_axis(eight, choice8, 1)) ** 2).sum(1)
    error6 = ((alpha - np.take_along_axis(six, choice6, 1)) ** 2).sum(1)
    use6 = (error6 < error8) & (least < most)                    # the six-step way is told by first <= second
    a0 = np.where(use6, least, top).astype(np.uint64)
    a1 = np.where(use6, most, bottom).astype(np.uint64)
    choice = np.where(use6[:, None], choice6, choice8).astype(np.uint64)
    choice[(~use6) & (top == bottom)] = 0
    steps = (choice << (3 * np.arange(16, dtype=np.uint64))).sum(1)

    out = np.zeros((len(blocks), 16), dtype=np.uint8)
    out[:, 0], out[:, 1] = a0, a1
    for i in range(6):
        out[:, 2 + i] = (steps >> np.uint64(8 * i)) & np.uint64(255)
    out[:, 8], out[:, 9], out[:, 10], out[:, 11] = p0 & 255, p0 >> 8, p1 & 255, p1 >> 8
    for i in range(4):
        out[:, 12 + i] = (bits >> (8 * i)) & 255
    return out.tobytes()


def dds(rgba):
    """A DDS file as the game's own are: the picture in the top left of a power of two, DXT5, no smaller copies."""
    h, w = rgba.shape[:2]
    H, W = power_of_two(h), power_of_two(w)
    whole = np.zeros((H, W, 4), dtype=np.uint8)
    whole[:h, :w] = rgba
    head = struct.pack("<4s7I36x", b"DDS ", 124, 0x81007, H, W, W * H, 0, 0) + b"NVTT" + struct.pack("<I", 0x20008)
    head += struct.pack("<2I4s5I", 32, 4, b"DXT5", 0, 0, 0, 0, 0) + struct.pack("<5I", 0x1000, 0, 0, 0, 0)
    assert len(head) == 128
    return head + dxt5(whole), (W, H)


def deflated(data):
    packer = zlib.compressobj(9, zlib.DEFLATED, -15)
    return packer.compress(data) + packer.flush()


def twips(units):
    return int(round(units * 20))


def art(name, picture, at, fine, clip, previews):
    """One of our pictures for the header: its data, the row that describes the file, and the row for the table."""
    dots, corner, unit = fitted(picture, at, fine)
    file, size = dds(dots)
    if previews:
        Image.fromarray(dots, "RGBA").save(previews / f"{name}.png")
        (previews / f"{name}.dds").write_bytes(file)
    packed = deflated(file)
    text = base64.b64encode(packed).decode()
    lines = "\n".join(f'    "{text[i:i + 140]}",' for i in range(0, len(text), 140))
    data = (f"inline constexpr std::string_view k{name}Data[] = {{\n{lines}\n}};\n"
            f"inline constexpr TitleFile k{name}File = {{k{name}Data, {len(packed)}, {len(file)}, 0x{zlib.crc32(file):08X}}};\n")
    place = f"{{{int(round(unit * 65536))}, {twips(corner[0] - clip[0])}, {twips(corner[1] - clip[1])}}}"
    return data, f"{{{size[0]}, {size[1]}, {dots.shape[1]}, {dots.shape[0]}, {place}}}"


def main():
    parser = argparse.ArgumentParser(description=__doc__.splitlines()[0])
    parser.add_argument("font", help="Anton-Regular.ttf")
    parser.add_argument("--preview", type=Path, help="a folder for the pictures as PNG and DDS, to look at")
    parser.add_argument("--out", type=Path, default=Path(__file__).resolve().parent.parent / "src" / "menu" / "title_art.h")
    args = parser.parse_args()
    look = look_crown(args.font)
    if args.preview:
        args.preview.mkdir(parents=True, exist_ok=True)
    name_data, name_row = art("Name", *look["name"], LOGO_CLIP, args.preview)
    online_data, online_row = art("Online", *look["online"], PLATE_CLIP, args.preview)
    scale, x, y = look["logo"]
    # The logo's picture has its oval's middle in column 511; its shape has its own middle at 0.
    logo_x = x / 2 - ((511 / LOGO_TEXELS[0] - 0.5) * LOGO_UNITS[0]) * scale - LOGO_CLIP[0]
    wx, wy, wk = look["words"]
    out = f"""// Made by scripts/title_name.py from the open font Anton, SIL Open Font License 1.1: see third_party/README.md.
// Our own lettering for the title screen, and the table that says where everything on it goes. Nothing of the game's is in here.
// Don't edit: run the script. Only menu/title_name.cpp needs this file.
#pragma once

#include "menu/title_name.h"

namespace sf3tsoereborn::menu::title_art {{

{name_data}
{online_data}
// ---- The table: one look of the title screen. Another look is another run of the script. ----
inline constexpr TitleLook kLook = {{
    .logo = {{{int(round(scale * 65536))}, {twips(logo_x)}, {twips(y / 2 - LOGO_CLIP[1])}}},
    .name = {name_row},
    .name_behind = {"true" if look["behind"] else "false"},
    .online = {online_row},
    .words = {{{int(round(wk / 2 * 65536))}, {twips(wx / 2 - PLATE_CLIP[0])}, {twips(wy / 2 - PLATE_CLIP[1])}}},
    .words_first_row = {WORDS_ROWS[0]},
    .words_end_row = {WORDS_ROWS[1]},
    .start_shift = {twips(START_SHIFT)},
    .logo_picture = 0x{LOGO_FNV:016X},
    .words_picture = 0x{WORDS_FNV:016X},
}};

}}  // namespace sf3tsoereborn::menu::title_art
"""
    args.out.write_text(out, encoding="utf-8", newline="\n")
    print(f"{args.out}: {len(out) // 1024} KB", file=sys.stderr)


if __name__ == "__main__":
    main()

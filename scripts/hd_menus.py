#!/usr/bin/env python3
"""Makes sharper menu pictures from the player's own game files, with Real-ESRGAN on this PC's graphics card.

The result is a mod in mods/hd-menus that the game loads by itself: Esc, Extras turns it off. Nothing in assets/ is
changed, and the pictures must never be shared or committed: they're made from the game's own. See docs/hd-menus.md.
"""
import argparse
import hashlib
import io
import os
import shutil
import struct
import subprocess
import sys
import time
import traceback
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools" / "hd-menus"
MOD = ROOT / "mods" / "hd-menus"
PACKAGES = ["numpy", "pillow", "xxhash"]

UPSCALER = {
    "win32": ("realesrgan-ncnn-vulkan-20220424-windows.zip", "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d"),
    "linux": ("realesrgan-ncnn-vulkan-20220424-ubuntu.zip", "e5aa6eb131234b87c0c51f82b89390f5e3e642b7b70f2b9bbe95b6a285a40c96"),
}
URL = "https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/"
# The one for photos. The one for drawn art (realesrgan-x4plus-anime) makes these painted faces into cartoons and changes the eyes.
MODEL = "realesrgan-x4plus"
AI_SCALE = 4

# Between the eyes of each character, in the game's own picture, and for the larger ones how much larger the face is. An upscaler makes eyes too white and too bright, and that's what one
# looks at first, so there the result is held closest to the original.
EYES = {
    "akuma": (150, 98), "alex": (143, 80), "chun-li": (269, 77), "dudley": (163, 77), "elena": (330, 102), "gill": (226, 63),
    "hugo": (268, 52), "ibuki": (166, 132), "ken": (254, 62), "makoto": (216, 124), "necro": (278, 135), "oro": (160, 85),
    "q": (169, 113), "remy": (145, 75), "ryu": (225, 75), "sean": (146, 88), "twelve": (154, 166), "urien": (217, 55),
    "yang": (228, 60), "yun": (202, 65),
    # Character select and the screen before a fight
    "204_akuma": (769, 275, 2.2), "204_alex": (738, 173, 2), "204_basketball": (341, 261, 2.2), "204_chun-li": (414, 237, 2),
    "204_dudley": (828, 140, 2), "204_elena": (337, 226, 2), "204_gill": (870, 174, 2), "204_hugo": (684, 210, 2),
    "204_ibuki": (494, 309, 2), "204_ken": (535, 212, 2), "204_makoto": (367, 269, 2), "204_necro": (808, 170, 2.4),
    "204_oro": (292, 203, 1.8), "204_q": (346, 246, 2.2), "204_remy": (602, 231, 2), "204_ryu": (697, 190, 2), "204_sean": (471, 239, 2),
    "204_twelve": (599, 400, 2.4), "204_urien": (751, 202, 2), "204_yang": (371, 210, 2), "204_yun": (422, 190, 1.6),
}

# Small portraits that are the big ones from character select, made small: they're drawn again from those, so nothing's made up.
# (part of the picture: left, top, width, height, or zeros for all of it; the big one; mirrored; its size across and down; its place)
REDRAWN = {
    "commandList_I75": [((0, 0, 0, 0), "204_Akuma", True, 0.2556, 0.2561, -28.0714, -30.5793)],
    "commandList_I77": [((0, 0, 0, 0), "204_Alex", True, 0.2792, 0.2793, -95.7726, -14.6215)],
    "commandList_I79": [((0, 0, 0, 0), "204_Chun-Li", True, 0.2588, 0.263, -93.4071, -22.4865)],
    "commandList_I7B": [((0, 0, 0, 0), "204_Dudley", True, 0.2654, 0.2686, -71.6867, -11.7928)],
    "commandList_I7D": [((0, 0, 0, 0), "204_Elena", True, 0.2881, 0.2926, -132.5935, -26.9334)],
    "commandList_I7F": [((0, 0, 0, 0), "204_Gill", True, 0.318, 0.3221, -81.1573, -22.7713)],
    "commandList_I81": [((0, 0, 0, 0), "204_Hugo", True, 0.2263, 0.2291, -61.704, -10.4308)],
    "commandList_I83": [((0, 0, 0, 0), "204_Ibuki", True, 0.3154, 0.3162, -74.0784, -31.7819)],
    "commandList_I85": [((0, 0, 0, 0), "204_Ken", False, 0.2848, 0.2871, -77.7949, -16.3844)],
    "commandList_I87": [((0, 0, 0, 0), "204_Makoto", True, 0.2775, 0.2809, -57.2118, -24.6713)],
    "commandList_I89": [((0, 0, 0, 0), "204_Necro", True, 0.3156, 0.3215, -3.1126, -9.3983)],
    "commandList_I8B": [((0, 0, 0, 0), "204_Oro", False, 0.2726, 0.277, -12.2183, -28.3086)],
    "commandList_I8F": [((0, 0, 0, 0), "204_Remy", True, 0.3183, 0.3198, -71.0022, -36.7582)],
    "commandList_I91": [((0, 0, 0, 0), "204_Ryu", True, 0.277, 0.2824, -97.6452, -20.42)],
    "commandList_I93": [((0, 0, 0, 0), "204_Sean", True, 0.2896, 0.295, -13.3537, -25.6648)],
    "commandList_I95": [((0, 0, 0, 0), "204_Twelve", True, 0.2477, 0.2492, -39.006, -26.5842)],
    "commandList_I97": [((0, 0, 0, 0), "204_Urien", True, 0.3005, 0.3041, -46.3167, -14.6189)],
    "commandList_I99": [((0, 0, 0, 0), "204_Yang", True, 0.3586, 0.3621, -126.8302, -33.8281)],
    "commandList_I9B": [((0, 0, 0, 0), "204_Yun", True, 0.3275, 0.3323, -184.0374, -23.3582)],
    "portraits": [
        ((0, 0, 68, 68), "204_Akuma", True, 0.1338, 0.1336, -14.6504, -15.8607),
        ((80, 0, 68, 68), "204_Alex", True, 0.1463, 0.1462, -50.2645, -7.667),
        ((160, 0, 68, 68), "204_Chun-Li", True, 0.138, 0.1377, -49.9649, -11.7742),
        ((240, 0, 68, 68), "204_Dudley", True, 0.1405, 0.1406, -37.8495, -6.228),
        ((320, 0, 68, 68), "204_Elena", True, 0.1539, 0.153, -71.0249, -14.0553),
        ((400, 0, 68, 68), "204_Gill", True, 0.1687, 0.1686, -43.0196, -11.9977),
        ((480, 0, 68, 68), "204_Hugo", True, 0.1201, 0.1203, -32.7241, -5.5322),
        ((560, 0, 68, 68), "204_Ibuki", True, 0.1668, 0.1666, -38.9817, -16.9375),
        ((640, 0, 68, 68), "204_Ken", False, 0.1502, 0.1507, -40.8411, -8.7225),
        ((720, 0, 68, 68), "204_Makoto", True, 0.1472, 0.1472, -30.277, -12.8998),
        ((0, 80, 68, 68), "204_Necro", True, 0.1682, 0.1683, -1.7698, -4.9434),
        ((80, 80, 68, 68), "204_Oro", False, 0.1451, 0.145, -6.6027, -14.8535),
        ((240, 80, 68, 68), "204_Remy", True, 0.1672, 0.1675, -36.9026, -19.3389),
        ((320, 80, 68, 68), "204_Ryu", True, 0.1477, 0.1476, -52.2661, -10.6133),
        ((400, 80, 68, 68), "204_Sean", True, 0.1539, 0.1545, -7.1167, -13.5058),
        ((480, 80, 68, 68), "204_Twelve", True, 0.1313, 0.1319, -20.5271, -14.5512),
        ((560, 80, 68, 68), "204_Urien", True, 0.1593, 0.1598, -24.4028, -7.7719),
        ((640, 80, 68, 68), "204_Yang", True, 0.1902, 0.1896, -67.1103, -17.7765),
        ((720, 80, 68, 68), "204_Yun", True, 0.1729, 0.1736, -97.0244, -12.0407),
    ],
    "replaybrowser_I44": [((0, 0, 0, 0), "204_Akuma", True, 0.2495, 0.3355, -25.2724, -14.7067)],
    "replaybrowser_I46": [((0, 0, 0, 0), "204_Alex", True, 0.276, 0.3708, -94.779, -19.4578)],
    "replaybrowser_I48": [((0, 0, 0, 0), "204_Chun-Li", True, 0.2573, 0.3457, -92.869, -29.5342)],
    "replaybrowser_I4A": [((0, 0, 0, 0), "204_Dudley", True, 0.2632, 0.3534, -70.9359, -15.681)],
    "replaybrowser_I4C": [((0, 0, 0, 0), "204_Elena", True, 0.2885, 0.3876, -132.6802, -35.5266)],
    "replaybrowser_I4E": [((0, 0, 0, 0), "204_Gill", True, 0.3173, 0.4255, -80.9009, -4.8127)],
    "replaybrowser_I50": [((0, 0, 0, 0), "204_Hugo", True, 0.2247, 0.3025, -61.255, -1.4954)],
    "replaybrowser_I52": [((0, 0, 0, 0), "204_Ibuki", True, 0.3115, 0.4178, -72.7465, -24.7095)],
    "replaybrowser_I54": [((0, 0, 0, 0), "204_Ken", False, 0.2835, 0.376, -77.2027, -21.5097)],
    "replaybrowser_I56": [((0, 0, 0, 0), "204_Makoto", True, 0.2758, 0.3703, -56.836, -32.6491)],
    "replaybrowser_I58": [((0, 0, 0, 0), "204_Necro", True, 0.3125, 0.4209, -3.0651, -12.2559)],
    "replaybrowser_I5A": [((0, 0, 0, 0), "204_Oro", False, 0.2723, 0.366, -12.2748, -37.4282)],
    "replaybrowser_I5E": [((0, 0, 0, 0), "204_Remy", True, 0.315, 0.4228, -69.6887, -28.5556)],
    "replaybrowser_I60": [((0, 0, 0, 0), "204_Ryu", True, 0.2834, 0.381, -100.1445, -27.5577)],
    "replaybrowser_I62": [((0, 0, 0, 0), "204_Sean", True, 0.2895, 0.3909, -13.4163, -34.3789)],
    "replaybrowser_I64": [((0, 0, 0, 0), "204_Twelve", True, 0.2477, 0.3316, -38.7199, -17.7826)],
    "replaybrowser_I66": [((0, 0, 0, 0), "204_Urien", True, 0.2966, 0.3994, -45.4238, -19.4341)],
    "replaybrowser_I68": [((0, 0, 0, 0), "204_Yang", True, 0.3582, 0.4816, -126.2862, -45.3692)],
    "replaybrowser_I6A": [((0, 0, 0, 0), "204_Yun", True, 0.3244, 0.4361, -182.1046, -30.3178)],
}

# Other small or painted pictures of people. gentle() leaves ragged seams in faces, so these take the AI's whole picture.
PEOPLE = {"commandList_I8D", "replaybrowser_I5C", "Thumbnail_atlas", "Thumbnail_gray_atlas", "StagePhotos_atlas", "upSell_I10", "upSell_IC",
          "upSell_IE", "startscreen_I2D", "startscreen_I39", "startscreen_I3C", "startscreen_I3F", "startscreen_I42", "portraits"}

# Lettered buttons so small that the AI made up its own letters. The game's own stay.
KEPT = {"controlConfig_I14", "controlConfig_I16", "controlConfig_I18", "controlConfig_I1A", "controlConfig_I25", "controlConfig_I29", "ingame_IA1"}
TINY = 64  # Up to this size, seams show too: these take the AI's whole picture as well.
VERSION = 3  # 2: some small ones are made another way, and those from before are made again: outdated(). 3: all_different()
ROOM = 5_000_000_000  # bytes for all of it

# What there is: (name, zip in assets/zip, start of the names in it, way, times larger)
#   painted    large paintings of characters: the AI's picture, with the eyes held close to the original (EYES)
#   graphics   everything else: the AI draws edges, letters and faces; rough walls and soft shades stay as they were (gentle())
# Pictures that only show for a sixtieth of a second, and plain backgrounds, are made 2 times larger. That's half the memory.
SETS = [
    ("main menu characters", "mainmenu.zip", "flashtextures/mainmenu/", "painted", 3),
    ("character portraits", "hirez.wad.zip", "hirez/cs_portraits/", "painted", 3),
    ("character select", "hirez.wad.zip", "hirez/charsel/", "graphics", 3),
    ("character select", "hirez.wad.zip", "hirez/cs_misc/", "graphics", 3),
    ("character select animations", "hirez.wad.zip", "hirez/cs_anims/", "graphics", 2),
    ("Super Art names", "hirez_loc.en.wad.zip", "hirez_loc/", "graphics", 3),
    ("Super Art names", "hirez_loc.jp.wad.zip", "hirez_loc/", "graphics", 3),
    ("fight screen", "hirez.wad.zip", "hirez/hud/", "graphics", 3),
    ("fight screen", "hirez.wad.zip", "hirez/stage/", "graphics", 3),
    ("fight screen animations", "hirez.wad.zip", "hirez/hud_anims/", "graphics", 2),
    ("win and end screens", "hirez.wad.zip", "hirez/endscreens/", "graphics", 3),
    ("menus", "screens.zip", "flash/", "graphics", 3),
    ("start screen", "startscreen.wad.zip", "startscreen/", "graphics", 3),
]
LEFT_ALONE = "left-as-they-are.txt"
SMALLEST = 17  # The console keeps smaller pictures in another way, and nothing's to be won with them.


PROGRESS = None  # a file for the game's own menu, which starts this with --progress: src/menu/hd_pictures.cpp


def tell(state, done=0, total=0, text=""):
    """state: busy, done or failed. A whole new file each time, so that it's never read half."""
    if PROGRESS:
        fresh = PROGRESS.with_suffix(".part")
        fresh.write_text(f"{state}\n{done}\n{total}\n{text}\n", encoding="utf-8")
        for _ in range(20):
            try:
                fresh.replace(PROGRESS)
                return
            except PermissionError:  # it's being read just now
                time.sleep(0.05)


def stop(text):
    print("\n" + text)
    tell("failed", text=text)
    sys.exit(1)


def write_log(text):
    log = ROOT / "logs" / "hd-menus.log"
    log.parent.mkdir(exist_ok=True)
    log.write_text(text, encoding="utf-8")


def get_packages():
    folder = TOOLS / f"python{sys.version_info.major}{sys.version_info.minor}"
    sys.path.insert(0, str(folder))
    try:
        import numpy, PIL, xxhash  # noqa: F401, E401
        return
    except ImportError:
        pass
    print("Getting three Python packages (once)...")
    tell("busy", text="Downloading three Python packages")
    done = subprocess.run([sys.executable, "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "--only-binary=:all:",
                           "--target", str(folder), *PACKAGES], stderr=subprocess.PIPE, text=True, errors="replace")
    if done.returncode:
        write_log(done.stderr or "")
        stop("The Python packages couldn't be installed. Check the internet connection and try again, or send Claude logs\\hd-menus.log.")


def get_upscaler():
    if sys.platform not in UPSCALER:
        stop("This works on Windows and Linux only.")
    name, wanted = UPSCALER[sys.platform]
    folder = TOOLS / "realesrgan"
    program = folder / ("realesrgan-ncnn-vulkan.exe" if sys.platform == "win32" else "realesrgan-ncnn-vulkan")
    if (folder / "complete").exists():
        return program
    print("Getting the AI upscaler, Real-ESRGAN (about 45 MB, once)...")
    tell("busy", text="Downloading the AI upscaler (45 MB)")
    try:
        with urllib.request.urlopen(URL + name, timeout=60) as answer:
            data = answer.read()
    except OSError as error:
        stop(f"The download didn't work: {error}")
    if hashlib.sha256(data).hexdigest() != wanted:
        stop("The download isn't the file it should be, so it wasn't used. Tell Claude.")
    shutil.rmtree(folder, ignore_errors=True)
    folder.mkdir(parents=True)
    with zipfile.ZipFile(io.BytesIO(data)) as archive:
        for entry in archive.namelist():
            if entry.startswith("models/") or entry.startswith("vcomp") or entry == program.name:
                archive.extract(entry, folder)
    program.chmod(0o755)
    (folder / "complete").touch()
    return program


# ---- What the engine knows a picture by: XXH3 of the bytes as the console's graphics chip reads them ----

BLOCK = {b"DXT1": 8, b"DXT5": 16}  # bytes for 4 by 4 dots


def tiled_offset(x, y, pitch, log2=4):
    """Of a block of 16 bytes (log2 4) or 8 (3); the same as GetTiledOffset2D in the toolkit. x and y may be arrays."""
    macro = ((x >> 5) + (y >> 5) * (pitch >> 5)) << (log2 + 7)
    micro = ((x & 7) + ((y & 0xE) << 2)) << log2
    offset = macro + ((micro & ~0xF) << 1) + (micro & 0xF) + ((y & 1) << 4)
    return (((offset & ~0x1FF) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2)
            + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6) + (offset & 0x3F))


def guest_bytes(blocks, width, height, block=16, tiled=True):
    """DXT blocks of a file, as the game's loader leaves them in memory, with the bytes of each half swapped: tiled for the menus,
    in plain rows for what's in hirez*.wad.zip. What the picture doesn't fill is zero; src/menu/clean_pictures.cpp sees to that."""
    import numpy as np
    if not tiled:
        columns, rows = (width + 3) // 4, (height + 3) // 4
        pitch = ((columns + 31) & ~31) * block
        memory = np.zeros((rows, pitch), np.uint8)
        source = np.frombuffer(blocks, np.uint8, columns * rows * block).reshape(-1, 2)[:, ::-1]
        memory[:, :columns * block] = source.reshape(rows, columns * block)
        return memory.tobytes()[:(rows - 1) * pitch + columns * block]
    log2 = {8: 3, 16: 4}[block]
    columns, rows = (width + 3) // 4, (height + 3) // 4
    pitch = (columns + 31) & ~31
    size = int(tiled_offset((columns - 1) & ~31, (rows - 1) & ~31, pitch, log2)) + (0x400 << log2)
    source = np.frombuffer(blocks, np.uint8, columns * rows * block).reshape(-1, 2)[:, ::-1].reshape(-1, block)
    y, x = np.mgrid[0:rows, 0:columns]
    at = tiled_offset(x.ravel(), y.ravel(), pitch, log2) // block
    memory = np.zeros((max(size // block, int(at.max()) + 1), block), np.uint8)
    memory[at] = source
    return memory.tobytes()[:size]


def fingerprints(data, dumps, tiled):
    import xxhash
    height, width = struct.unpack_from("<II", data, 12)
    blocks, block = data[128:], BLOCK[data[84:88]]
    found = {xxhash.xxh3_64_hexdigest(guest_bytes(blocks, width, height, block, tiled))}
    # Pictures the game wrote out itself (texture_dump_enabled) carry the fingerprint in their name: a way out for a picture
    # that the game holds differently.
    found |= dumps.get((width, height, hashlib.sha1(blocks[:(width + 3) // 4 * ((height + 3) // 4) * block]).digest()), set())
    return found


def read_dumps():
    dumps = {}
    for path in (ROOT / "dumps").rglob("*.dds"):
        data = path.read_bytes()
        if data[:4] == b"DDS " and data[84:88] in BLOCK and len(path.stem) >= 16:
            height, width = struct.unpack_from("<II", data, 12)
            blocks = data[128:128 + (width + 3) // 4 * ((height + 3) // 4) * BLOCK[data[84:88]]]
            dumps.setdefault((width, height, hashlib.sha1(blocks).digest()), set()).add(path.stem[:16].lower())
    return dumps


# ---- Pictures ----

def fill_clear_parts(rgba):
    """Where a picture is clear, its colour is often black, and the AI would draw that into the edges. Use the nearest colours."""
    import numpy as np
    from PIL import Image
    colour, alpha = rgba[..., :3].astype(np.float32), rgba[..., 3]
    solid = (alpha > 8).astype(np.float32)
    out, known = colour * solid[..., None], solid
    height, width = alpha.shape
    size, layers = (width, height), []
    while min(size) > 1:
        size = (max(1, size[0] // 2), max(1, size[1] // 2))
        shrink = lambda a: np.asarray(Image.fromarray(a).resize(size, Image.Resampling.BOX))  # noqa: E731
        weight = shrink(solid)
        layers.append(np.dstack([shrink(colour[..., c] * solid) for c in range(3)] + [weight]))
    for layer in layers:
        big = np.dstack([np.asarray(Image.fromarray(layer[..., c]).resize((width, height), Image.Resampling.BILINEAR)) for c in range(4)])
        use = (known == 0) & (big[..., 3] > 0.01)
        out[use] = big[use, :3] / big[use, 3:]
        known = np.where(use, 1, known)
    return np.clip(out + 0.5, 0, 255).astype(np.uint8)


def blur(picture, sigma):
    import numpy as np
    reach = max(1, int(3 * sigma + 0.5))
    weights = np.exp(-0.5 * (np.arange(-reach, reach + 1) / sigma) ** 2).astype(np.float32)
    weights /= weights.sum()
    for axis in (0, 1):
        edges = [(0, 0)] * picture.ndim
        edges[axis] = (reach, reach)
        padded = np.pad(picture, edges, mode="edge")
        length = picture.shape[axis]
        picture = sum(w * np.take(padded, range(i, i + length), axis) for i, w in enumerate(weights))
    return picture


def larger(picture, width, height, how="BICUBIC"):
    import numpy as np
    from PIL import Image
    way = Image.Resampling[how]
    return np.dstack([np.asarray(Image.fromarray(picture[..., c]).resize((width, height), way)) for c in range(picture.shape[2])])


def hold_to(original, large, sigma, times, strength):
    """Moves the large picture's colours to the original's: made small again, it should be the original. The larger sigma is,
    the less it cares about fine differences, which are mostly the noise of the game's compression."""
    import numpy as np
    height, width, colours = original.shape
    scale = large.shape[0] // height
    original, large = original.astype(np.float32), large.astype(np.float32)
    for _ in range(times):
        small = large.reshape(height, scale, width, scale, colours).mean((1, 3))
        wrong = blur(original - small, sigma) if sigma else original - small
        large = np.clip(large + strength * larger(wrong, width * scale, height * scale), 0, 255)
    return large


def painted(title, original, large):
    import numpy as np
    scale = large.shape[0] // original.shape[0]
    result = hold_to(original, large, 1.6, 2, 1.0)
    if title.lower() in EYES:
        x, y, face = (*EYES[title.lower()], 1)[:3]
        top, left = max(int(y - 50 * face), 0), max(int(x - 80 * face), 0)
        part = original[top:int(y + 50 * face), left:int(x + 80 * face)]
        height, width = part.shape[:2]
        place = (slice(top * scale, (top + height) * scale), slice(left * scale, (left + width) * scale))
        close = hold_to(part, large[place], 0.6 if face == 1 else 1.1, 3, 0.8)
        rows, columns = np.mgrid[0:height * scale, 0:width * scale] / scale
        far = np.sqrt(((columns - (x - left)) / (38 * face)) ** 2 + ((rows - (y - top)) / (16 * face)) ** 2)
        much = np.clip((1.35 - far) / 0.7, 0, 1)
        much = (much * much * (3 - 2 * much))[..., None]  # no edge to be seen
        result[place] = result[place] * (1 - much) + close * much
    return result


def contrast(picture):
    """The largest difference to be found around each dot: high at an edge, low on a wall or a soft shade."""
    import numpy as np
    from PIL import Image, ImageFilter
    most = 0
    for c in range(picture.shape[2]):
        image = Image.fromarray(picture[..., c])
        high, low = image.filter(ImageFilter.MaxFilter(5)), image.filter(ImageFilter.MinFilter(5))
        most = np.maximum(most, np.asarray(high, np.float32) - np.asarray(low, np.float32))
    return blur(most, 1.0)


def edges(picture):
    import numpy as np
    edge = np.clip((contrast(picture) - 40) / 50, 0, 1)
    return edge * edge * (3 - 2 * edge)


def gentle(original, large):
    """The AI's edges, but the original's rough walls and soft shades, which it would smear or give lines of its own."""
    import numpy as np
    height, width = large.shape[:2]
    plain = larger(original.astype(np.float32), width, height, "LANCZOS")
    edge = larger(edges(original)[..., None], width, height, "BILINEAR").reshape(height, width, 1)
    return np.clip(plain * (1 - edge) + hold_to(original, large, 0.6, 2, 0.8) * edge, 0, 255)


def placed(big, mirrored, across, down, left, top, width, height, scale):
    """A big portrait, made small and put where it is in a small picture, `scale` times larger than there. Colours times alpha."""
    import numpy as np
    from PIL import Image
    if mirrored:
        big = big[:, ::-1]
    big = big.astype(np.float32)
    big[..., :3] *= big[..., 3:] / 255
    # Room around it, so that the part to show is always inside
    x, y = -left / across, -top / down
    wide, high = width / across, height / down
    room = int(max(0, -x, -y, x + wide - big.shape[1], y + high - big.shape[0])) + 8
    big = np.pad(big, ((room, room), (room, room), (0, 0)))
    box = (x + room, y + room, x + room + wide, y + room + high)
    size = (width * scale, height * scale)
    return np.clip(np.dstack([np.asarray(Image.fromarray(big[..., c]).resize(size, Image.Resampling.BICUBIC, box=box)) for c in range(4)]), 0, 255)


def redrawn(small, other, big, mirrored, across, down, left, top):
    """The small picture, with the person from the big one. `other` is the AI's, for what the big one doesn't have."""
    import numpy as np
    from PIL import Image, ImageFilter
    height, width = small.shape[:2]
    scale = other.shape[0] // height
    person = placed(big, mirrored, across, down, left, top, width, height, scale)
    here = person.reshape(height, scale, width, scale, 4).mean((1, 3))
    # What's behind: the small picture without the person, and a little around them
    near = np.asarray(Image.fromarray(here[..., 3].astype(np.uint8)).filter(ImageFilter.MaxFilter(5)))
    behind = fill_clear_parts(np.dstack([small, np.where(near > 6, 0, 255).astype(np.uint8)]))
    behind = larger(blur(behind.astype(np.float32), 0.7), width * scale, height * scale)
    result = np.clip(person[..., :3] + behind * (1 - person[..., 3:] / 255), 0, 255)
    result = hold_to(small, result, 2.5, 2, 1.0)  # the small ones have slightly other colours
    # Where that isn't what the small picture shows, the big one ends or something else is in front.
    wrong = np.abs(result.reshape(height, scale, width, scale, 3).mean((1, 3)) - small).max(2)
    trust = np.clip((60 - blur(wrong, 1.5)) / 20, 0, 1)
    whole = placed(np.full_like(big, 255), mirrored, across, down, left, top, width, height, 1)[..., 3] / 255
    inside = np.clip(1 - blur(1 - whole, 2.0) * 2, 0, 1)  # over a few dots, so that no line shows
    trust = trust * inside
    trust = larger(trust[..., None].astype(np.float32), width * scale, height * scale, "BILINEAR").reshape(height * scale, width * scale, 1)
    return result * trust + other * (1 - trust)


def finish(title, way, rgba, colour, large, large_alpha, portraits=None):
    """Colours, and how solid each dot is, from the AI's two pictures."""
    import numpy as np
    alpha = rgba[..., 3:]
    if way == "painted":
        result = painted(title, colour, large)
        solid = large_alpha.astype(np.float32)
    elif title in PEOPLE or title in REDRAWN or max(rgba.shape[:2]) <= TINY:
        result, solid = painted(title, colour, large), gentle(alpha, large_alpha)
        scale = large.shape[0] // colour.shape[0]
        for (left, top, width, height), name, *how in REDRAWN.get(title, ()) if portraits else ():
            width, height = width or colour.shape[1], height or colour.shape[0]
            place = (slice(top * scale, (top + height) * scale), slice(left * scale, (left + width) * scale))
            result[place] = redrawn(colour[top:top + height, left:left + width], result[place], portraits[name], *how)
    else:
        result = gentle(colour, large)
        solid = gentle(alpha, large_alpha)
    return np.clip(np.dstack([result, solid]) + 0.5, 0, 255).astype(np.uint8)


def write_dds(path, rgba):
    """The only kind the engine takes: plain, 8 bits each of red, green, blue and alpha."""
    height, width = rgba.shape[:2]
    head = struct.pack("<4s7I44x", b"DDS ", 124, 0x100F, height, width, width * 4, 0, 0)
    head += struct.pack("<2I4s5I", 32, 0x41, b"\0" * 4, 32, 0xFF, 0xFF00, 0xFF0000, 0xFF000000)
    head += struct.pack("<5I", 0x1000, 0, 0, 0, 0)
    assert len(head) == 128
    fresh = path.with_suffix(".part")
    fresh.write_bytes(head + rgba.tobytes())
    fresh.replace(path)


def upscale(program, folder, gpu):
    out = folder.with_name("out")
    shutil.rmtree(out, ignore_errors=True)
    out.mkdir()
    command = [str(program), "-i", str(folder), "-o", str(out), "-n", MODEL, "-s", str(AI_SCALE), "-f", "png",
               "-m", str(program.parent / "models")]
    if gpu is not None:
        command += ["-g", str(gpu)]
    done = subprocess.run(command, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
    wanted = {path.name for path in folder.iterdir()}
    if done.returncode or {path.name for path in out.iterdir()} != wanted:
        write_log(done.stderr or "")
        stop("The AI upscaler stopped with a mistake. Update the graphics driver and try again, or send Claude logs\\hd-menus.log.")
    return out


def all_different(textures):
    """Gives each picture a size that no other one has, a few dots larger where needed.

    The engine remembers a picture by its place in the game's memory and its size, and not by what's on it. The game uses a place again for
    the next picture, such as an arrow after a button. If the new one had the same size, the engine took the old one from its memory, so
    arrows and buttons swapped now and then. Of the same place and another size, it's a new one. On screen a few dots don't show."""
    import numpy as np
    from PIL import Image
    sizes = {}
    for path in sorted(textures.glob("*.dds")):
        with path.open("rb") as file:
            sizes[path] = struct.unpack_from("<II", file.read(20), 12)[::-1]
    taken, alike = set(), []
    for path, size in sizes.items():
        if size in taken:
            alike.append(path)
        taken.add(size)
    steps = sorted(((x, y) for x in range(40) for y in range(40)), key=lambda s: (s[0] + s[1], abs(s[0] - s[1])))
    for number, path in enumerate(alike):
        if number % 20 == 0:
            tell("busy", number, len(alike), "Getting the pictures ready")
        width, height = sizes[path]
        fresh = next((size for x, y in steps if (size := (width + x, height + y)) not in taken), None)
        if fresh is None:
            continue
        taken.add(fresh)
        rgba = np.frombuffer(path.read_bytes(), np.uint8, offset=128).reshape(height, width, 4)
        write_dds(path, np.asarray(Image.fromarray(rgba, "RGBA").resize(fresh, Image.Resampling.BICUBIC)))
    if alike:
        print(f"{len(alike)} pictures got a size of their own.")


def look_through(dumps, only):
    """All pictures, each once: many menus carry the same ones."""
    jobs, seen = [], set()
    for name, archive_name, start, way, scale in SETS:
        source = ROOT / "assets" / "zip" / archive_name
        if not source.exists():
            if archive_name == SETS[0][1]:
                stop("The game's files aren't in the assets folder yet. Run Setup.bat first.")
            continue
        with zipfile.ZipFile(source) as archive:
            for entry in sorted(e for e in archive.namelist() if e.lower().startswith(start) and e.lower().endswith(".dds")):
                data, title = archive.read(entry), Path(entry).stem
                if data[:4] != b"DDS " or data[84:88] not in BLOCK or min(struct.unpack_from("<II", data, 12)) < SMALLEST:
                    continue
                tiled = not archive_name.startswith("hirez")
                marks = sorted(fingerprints(data, dumps, tiled))
                if not tiled:
                    # The first version of this script took all pictures for tiled. Those only need their right name.
                    was = MOD / "textures" / f"{next(iter(fingerprints(data, {}, True)))}.dds"
                    now = was.with_name(f"{marks[0]}.dds")
                    if was != now and was.exists() and not now.exists():
                        was.rename(now)
                if title in KEPT:
                    (MOD / "textures" / f"{marks[0]}.dds").unlink(missing_ok=True)
                    continue
                if marks[0] in seen or only and title not in only:
                    continue
                seen.update(marks)
                jobs.append((name, title, way, scale, marks, data))
    return jobs


def outdated(job):
    return job[2] == "graphics" and (job[1] in PEOPLE or job[1] in REDRAWN or max(struct.unpack_from("<II", job[5], 12)) <= TINY)


def big_portraits():
    import numpy as np
    from PIL import Image
    wanted = {name for parts in REDRAWN.values() for _, name, *_ in parts}
    found = {}
    with zipfile.ZipFile(ROOT / "assets" / "zip" / "hirez.wad.zip") as archive:
        for entry in archive.namelist():
            if Path(entry).stem in wanted and entry.lower().endswith(".dds"):
                found[Path(entry).stem] = np.asarray(Image.open(io.BytesIO(archive.read(entry))).convert("RGBA"))
    return found


def make(jobs, program, args, textures, portraits):
    import numpy as np
    from PIL import Image
    work = TOOLS / "work"
    shutil.rmtree(work, ignore_errors=True)
    (work / "in").mkdir(parents=True)
    pictures = []
    for number, (_, title, way, scale, marks, data) in enumerate(jobs):
        rgba = np.asarray(Image.open(io.BytesIO(data)).convert("RGBA"))
        colour = fill_clear_parts(rgba)
        # Without edges there's nothing to make sharper, and the picture would only take up memory.
        if way == "graphics" and max((edges(colour) * (rgba[..., 3] > 8)).mean(), edges(rgba[..., 3:]).mean()) < 0.002:
            with (MOD / LEFT_ALONE).open("a", encoding="utf-8") as notes:
                notes.writelines(f"{mark} {title}\n" for mark in marks)
            pictures.append(None)
            continue
        Image.fromarray(colour).save(work / "in" / f"{number}-colour.png")
        shaped = rgba[..., 3].min() != rgba[..., 3].max()
        if shaped:
            Image.fromarray(np.repeat(rgba[..., 3:], 3, 2)).save(work / "in" / f"{number}-alpha.png")
        pictures.append((rgba, colour, shaped))
    if not any(pictures):
        return
    out = upscale(program, work / "in", args.gpu)
    for number, ((_, title, way, scale, marks, _), picture) in enumerate(zip(jobs, pictures)):
        if picture is None:
            continue
        rgba, colour, shaped = picture
        size = (rgba.shape[1] * scale, rgba.shape[0] * scale)
        read = lambda n, m: np.asarray(Image.open(out / f"{number}-{n}.png").convert(m).resize(size, Image.Resampling.LANCZOS))  # noqa: E731, B023
        alpha = read("alpha", "L")[..., None] if shaped else np.full((size[1], size[0], 1), rgba[0, 0, 3], np.uint8)
        result = finish(title, way, rgba, colour, read("colour", "RGB"), alpha, portraits)
        for mark in marks:
            write_dds(textures / f"{mark}.dds", result)
    shutil.rmtree(work, ignore_errors=True)


def batches(jobs):
    """A few at a time, so that the upscaler's start isn't paid for each, and a stop in the middle loses little."""
    batch, dots = [], 0
    for job in jobs:
        height, width = struct.unpack_from("<II", job[5], 12)
        if batch and (job[0] != batch[0][0] or len(batch) == 40 or dots + width * height > 4_000_000):
            yield batch
            batch, dots = [], 0
        batch.append(job)
        dots += width * height
    if batch:
        yield batch


def main():
    parser = argparse.ArgumentParser(description="Makes sharper menu pictures from your own game files.")
    parser.add_argument("--again", action="store_true", help="make them all again")
    parser.add_argument("--only", nargs="*", help="only these, by name")
    parser.add_argument("--gpu", type=int, help="number of the graphics card, if it takes the wrong one")
    parser.add_argument("--progress", type=Path, help="a file to write to how far it is")
    args = parser.parse_args()
    global PROGRESS
    PROGRESS = args.progress
    tell("busy", text="Starting")
    get_packages()
    program = get_upscaler()
    dumps = read_dumps()
    MOD.mkdir(parents=True, exist_ok=True)
    (MOD / "mod.toml").write_text('name = "HD menus"\nversion = "1"\nauthor = "made on this PC"\n'
                                  'description = "Menu pictures, upscaled by AI from your own game files"\n', encoding="utf-8")
    textures = MOD / "textures"
    textures.mkdir(exist_ok=True)
    print("Looking through the game's pictures...")
    tell("busy", text="Looking through the game's pictures")
    jobs = look_through(dumps, args.only)
    if args.again:
        (MOD / LEFT_ALONE).unlink(missing_ok=True)
    left = set((MOD / LEFT_ALONE).read_text(encoding="utf-8").split()) if (MOD / LEFT_ALONE).exists() else set()
    stamp = MOD / "version.txt"
    before = stamp.read_text(encoding="utf-8").strip() if stamp.exists() else ""
    if before != str(VERSION) and before != "2":
        for job in filter(outdated, jobs):
            for mark in job[4]:
                (textures / f"{mark}.dds").unlink(missing_ok=True)
        if not args.only:
            stamp.write_text("2\n", encoding="utf-8")
    todo = [job for job in jobs if args.again or not all(mark in left or (textures / f"{mark}.dds").exists() for mark in job[4])]
    print(f"{len(jobs)} pictures, {len(todo)} still to make." + (" You can close this and go on later." if todo else ""), flush=True)
    if len(todo) > 100 and shutil.disk_usage(MOD).free < ROOM:
        stop("There isn't enough room on this disk. The pictures need about 5 GB.")
    tell("busy", 0, len(todo), "Making the pictures")
    portraits = big_portraits() if any(job[1] in REDRAWN for job in todo) else {}
    done, begun = 0, time.monotonic()
    for batch in batches(todo):
        make(batch, program, args, textures, portraits)
        done += len(batch)
        tell("busy", done, len(todo), f"Making the pictures: {batch[0][0]}")
        print(f"  {done} of {len(todo)}  ({batch[0][0]}, {(time.monotonic() - begun) / 60:.0f} minutes so far)", flush=True)
    all_different(textures)
    if not args.only:
        stamp.write_text(f"{VERSION}\n", encoding="utf-8")
    # The engine reads the list of mods from this file only. It adds what's new in the folder by itself.
    listing = MOD.parent / "mods.toml"
    if not listing.exists():
        listing.write_text('[[mods]]\nid = "hd-menus"\nenabled = true\n', encoding="utf-8")
    print("\nStart the game to see them. For full sharpness: Esc, Display, Drawing size, 4K. Then start the game again.")
    tell("done", len(jobs), len(jobs))


if __name__ == "__main__":
    try:
        main()
    except Exception as error:  # nobody sees the window when the game runs this
        write_log(traceback.format_exc())
        tell("failed", text=f"It stopped with a mistake: {error}. More is in logs\\hd-menus.log.".replace("\n", " "))
        raise

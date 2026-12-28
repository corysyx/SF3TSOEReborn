#!/usr/bin/env python3
"""Makes sharper menu pictures from the player's own game files, with Real-ESRGAN on this PC's graphics card.

The result is a mod in mods/hd-menus that the game loads by itself: Esc, Game, "AI pictures" turns it off. Nothing in assets/ is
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


def stop(text):
    print("\n" + text)
    sys.exit(1)


def get_packages():
    folder = TOOLS / f"python{sys.version_info.major}{sys.version_info.minor}"
    sys.path.insert(0, str(folder))
    try:
        import numpy, PIL, xxhash  # noqa: F401, E401
        return
    except ImportError:
        pass
    print("Getting three Python packages (once)...")
    done = subprocess.run([sys.executable, "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "--only-binary=:all:",
                           "--target", str(folder), *PACKAGES])
    if done.returncode:
        stop("The Python packages couldn't be installed. Check the internet connection and try again.")


def get_upscaler():
    if sys.platform not in UPSCALER:
        stop("This works on Windows and Linux only.")
    name, wanted = UPSCALER[sys.platform]
    folder = TOOLS / "realesrgan"
    program = folder / ("realesrgan-ncnn-vulkan.exe" if sys.platform == "win32" else "realesrgan-ncnn-vulkan")
    if (folder / "complete").exists():
        return program
    print("Getting the AI upscaler, Real-ESRGAN (about 45 MB, once)...")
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


def guest_bytes(blocks, width, height, block=16):
    """DXT blocks of a file, as the game's loader leaves them in memory: tiled, with the bytes of each half swapped. What the
    picture doesn't fill is zero; src/menu/clean_pictures.cpp sees to that."""
    import numpy as np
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


def fingerprints(data, dumps):
    import xxhash
    height, width = struct.unpack_from("<II", data, 12)
    blocks, block = data[128:], BLOCK[data[84:88]]
    found = {xxhash.xxh3_64_hexdigest(guest_bytes(blocks, width, height, block))}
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


def finish(title, way, rgba, colour, large, large_alpha):
    """Colours, and how solid each dot is, from the AI's two pictures."""
    import numpy as np
    alpha = rgba[..., 3:]
    if way == "painted":
        result = painted(title, colour, large)
        solid = large_alpha.astype(np.float32)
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
        log = ROOT / "logs" / "hd-menus.log"
        log.parent.mkdir(exist_ok=True)
        log.write_text(done.stderr or "", encoding="utf-8")
        stop("The AI upscaler stopped with a mistake. Update the graphics driver and try again, or send Claude logs\\hd-menus.log.")
    return out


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
                marks = sorted(fingerprints(data, dumps))
                if marks[0] in seen or only and title not in only:
                    continue
                seen.update(marks)
                jobs.append((name, title, way, scale, marks, data))
    return jobs


def make(jobs, program, args, textures):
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
        result = finish(title, way, rgba, colour, read("colour", "RGB"), alpha)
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
    args = parser.parse_args()
    get_packages()
    program = get_upscaler()
    dumps = read_dumps()
    MOD.mkdir(parents=True, exist_ok=True)
    (MOD / "mod.toml").write_text('name = "HD menus"\nversion = "1"\nauthor = "made on this PC"\n'
                                  'description = "Menu pictures, upscaled by AI from your own game files"\n', encoding="utf-8")
    textures = MOD / "textures"
    textures.mkdir(exist_ok=True)
    print("Looking through the game's pictures...")
    jobs = look_through(dumps, args.only)
    if args.again:
        (MOD / LEFT_ALONE).unlink(missing_ok=True)
    left = set((MOD / LEFT_ALONE).read_text(encoding="utf-8").split()) if (MOD / LEFT_ALONE).exists() else set()
    todo = [job for job in jobs if args.again or not all(mark in left or (textures / f"{mark}.dds").exists() for mark in job[4])]
    print(f"{len(jobs)} pictures, {len(todo)} still to make." + (" You can close this and go on later." if todo else ""), flush=True)
    done, begun = 0, time.monotonic()
    for batch in batches(todo):
        make(batch, program, args, textures)
        done += len(batch)
        print(f"  {done} of {len(todo)}  ({batch[0][0]}, {(time.monotonic() - begun) / 60:.0f} minutes so far)", flush=True)
    # The engine reads the list of mods from this file only. It adds what's new in the folder by itself.
    listing = MOD.parent / "mods.toml"
    if not listing.exists():
        listing.write_text('[[mods]]\nid = "hd-menus"\nenabled = true\n', encoding="utf-8")
    print("\nStart the game to see them. For full sharpness: Esc, Game, Drawing size, 4K. Then start the game again.")


if __name__ == "__main__":
    main()

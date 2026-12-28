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
SCALE = 3  # the game draws for 1280x720, a third of 4K

# Between the eyes of each character, in the game's own picture. An upscaler makes eyes too white and too bright, and that's what one
# looks at first, so there the result is held closest to the original.
EYES = {
    "akuma": (150, 98), "alex": (143, 80), "chun-li": (269, 77), "dudley": (163, 77), "elena": (330, 102), "gill": (226, 63),
    "hugo": (268, 52), "ibuki": (166, 132), "ken": (254, 62), "makoto": (216, 124), "necro": (278, 135), "oro": (160, 85),
    "q": (169, 113), "remy": (145, 75), "ryu": (225, 75), "sean": (146, 88), "twelve": (154, 166), "urien": (217, 55),
    "yang": (228, 60), "yun": (202, 65),
}

# (zip in assets/zip, start of the names in it)
SETS = {"main menu characters": ("mainmenu.zip", "flashtextures/mainmenu/")}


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

def tiled_offset(x, y, pitch):
    """Of a block of 16 bytes; the same as GetTiledOffset2D in the toolkit. x and y may be arrays."""
    log2 = 4
    macro = ((x >> 5) + (y >> 5) * (pitch >> 5)) << (log2 + 7)
    micro = ((x & 7) + ((y & 0xE) << 2)) << log2
    offset = macro + ((micro & ~0xF) << 1) + (micro & 0xF) + ((y & 1) << 4)
    return (((offset & ~0x1FF) << 3) + ((y & 16) << 7) + ((offset & 0x1C0) << 2)
            + (((((y & 8) >> 2) + (x >> 3)) & 3) << 6) + (offset & 0x3F))


def guest_bytes(blocks, width, height):
    """DXT5 blocks of a file, as the game's loader leaves them in memory: tiled, with the bytes of each half swapped."""
    import numpy as np
    columns, rows = (width + 3) // 4, (height + 3) // 4
    pitch = (columns + 31) & ~31
    size = int(tiled_offset((columns - 1) & ~31, (rows - 1) & ~31, pitch)) + (0x400 << 4)
    source = np.frombuffer(blocks, np.uint8, columns * rows * 16).reshape(-1, 2)[:, ::-1].reshape(-1, 16)
    y, x = np.mgrid[0:rows, 0:columns]
    at = tiled_offset(x.ravel(), y.ravel(), pitch) // 16
    memory = np.zeros((max(size // 16, int(at.max()) + 1), 16), np.uint8)
    memory[at] = source
    return memory.tobytes()[:size]


def fingerprints(name, data, dumps):
    import xxhash
    height, width = struct.unpack_from("<II", data, 12)
    blocks = data[128:]
    found = {xxhash.xxh3_64_hexdigest(guest_bytes(blocks, width, height))}
    # Pictures the game wrote out itself (texture_dump_enabled) carry the fingerprint in their name. For sizes the console
    # can't hold as they are, that's the only way to know it.
    found |= dumps.get((width, height, hashlib.sha1(blocks[:(width + 3) // 4 * ((height + 3) // 4) * 16]).digest()), set())
    return found


def read_dumps():
    dumps = {}
    for path in (ROOT / "dumps").rglob("*.dds"):
        data = path.read_bytes()
        if data[:4] == b"DDS " and data[84:88] == b"DXT5" and len(path.stem) >= 16:
            height, width = struct.unpack_from("<II", data, 12)
            blocks = data[128:128 + (width + 3) // 4 * ((height + 3) // 4) * 16]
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


def hold_to(original, large, sigma, times, strength):
    """Moves the large picture's colours to the original's: made small again, it should be the original. The larger sigma is,
    the less it cares about fine differences, which are mostly the noise of the game's compression."""
    import numpy as np
    from PIL import Image
    height, width = original.shape[:2]
    original, large = original.astype(np.float32), large.astype(np.float32)
    for _ in range(times):
        small = large.reshape(height, SCALE, width, SCALE, 3).mean((1, 3))
        wrong = blur(original - small, sigma)
        big = np.dstack([np.asarray(Image.fromarray(wrong[..., c]).resize((width * SCALE, height * SCALE), Image.Resampling.BICUBIC))
                         for c in range(3)])
        large = np.clip(large + strength * big, 0, 255)
    return large


def faithful(title, original, large):
    import numpy as np
    result = hold_to(original, large, 1.6, 2, 1.0)
    if title in EYES:
        x, y = EYES[title]
        top, left = max(y - 50, 0), max(x - 80, 0)
        part = original[top:y + 50, left:x + 80]
        height, width = part.shape[:2]
        place = (slice(top * SCALE, (top + height) * SCALE), slice(left * SCALE, (left + width) * SCALE))
        close = hold_to(part, large[place], 0.6, 3, 0.8)
        rows, columns = np.mgrid[0:height * SCALE, 0:width * SCALE] / SCALE
        far = np.sqrt(((columns - (x - left)) / 38) ** 2 + ((rows - (y - top)) / 16) ** 2)
        much = np.clip((1.35 - far) / 0.7, 0, 1)
        much = (much * much * (3 - 2 * much))[..., None]  # no edge to be seen
        result[place] = result[place] * (1 - much) + close * much
    return np.clip(result + 0.5, 0, 255).astype(np.uint8)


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


def make(name, archive_name, start, program, args, dumps):
    import numpy as np
    from PIL import Image
    source = ROOT / "assets" / "zip" / archive_name
    if not source.exists():
        stop("The game's files aren't in the assets folder yet. Run Setup.bat first.")
    textures = MOD / "textures"
    textures.mkdir(parents=True, exist_ok=True)
    work = TOOLS / "work"
    count = 0
    with zipfile.ZipFile(source) as archive:
        entries = sorted(e for e in archive.namelist() if e.lower().startswith(start) and e.lower().endswith(".dds"))
        if args.only:
            entries = [e for e in entries if Path(e).stem in args.only]
        for number, entry in enumerate(entries, 1):
            data = archive.read(entry)
            title = Path(entry).stem
            if data[:4] != b"DDS " or data[84:88] != b"DXT5":
                print(f"  {title}: another kind of picture, left as it is")
                continue
            targets = [textures / f"{mark}.dds" for mark in sorted(fingerprints(entry, data, dumps))]
            ready = next((t for t in targets if t.exists()), None)
            if ready is None or args.again:
                print(f"  {number} of {len(entries)}: {title}", flush=True)
                rgba = np.asarray(Image.open(io.BytesIO(data)).convert("RGBA"))
                shutil.rmtree(work, ignore_errors=True)
                (work / "in").mkdir(parents=True)
                colour = fill_clear_parts(rgba)
                Image.fromarray(colour).save(work / "in" / "colour.png")
                Image.fromarray(np.repeat(rgba[..., 3:], 3, 2)).save(work / "in" / "alpha.png")
                out = upscale(program, work / "in", args.gpu)
                size = (rgba.shape[1] * SCALE, rgba.shape[0] * SCALE)
                read = lambda n, m: np.asarray(Image.open(out / n).convert(m).resize(size, Image.Resampling.LANCZOS))  # noqa: E731
                result = np.dstack([faithful(title, colour, read("colour.png", "RGB")), read("alpha.png", "L")])
                ready = targets[0]
                write_dds(ready, result)
            for target in targets:
                if target != ready and (args.again or not target.exists()):
                    shutil.copyfile(ready, target)
            count += 1
    shutil.rmtree(work, ignore_errors=True)
    return count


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
    for name, (archive_name, start) in SETS.items():
        print(f"Upscaling the {name}. This can take a few minutes...")
        count = make(name, archive_name, start, program, args, dumps)
        print(f"Done: {count} pictures.")
    # The engine reads the list of mods from this file only. It adds what's new in the folder by itself.
    listing = MOD.parent / "mods.toml"
    if not listing.exists():
        listing.write_text('[[mods]]\nid = "hd-menus"\nenabled = true\n', encoding="utf-8")
    print("\nStart the game to see them. For full sharpness: Esc, Game, Drawing size, 4K. Then start the game again.")


if __name__ == "__main__":
    main()

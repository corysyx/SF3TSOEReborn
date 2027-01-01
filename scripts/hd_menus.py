#!/usr/bin/env python3
"""Makes sharper menu pictures from the player's own game files, with Real-ESRGAN on this PC's graphics card.

The result is a mod in mods/hd-menus that the game loads by itself: Esc, Extras turns it off. Nothing in assets/ is
changed, and the pictures must never be shared or committed: they're made from the game's own. See docs/hd-menus.md.
"""
import argparse
import collections
import errno
import getpass
import hashlib
import io
import os
import platform
import re
import shutil
import signal
import struct
import subprocess
import sys
import sysconfig
import time
import traceback
import urllib.request
import zipfile
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
TOOLS = ROOT / "tools" / "hd-menus"
MOD = ROOT / "mods" / "hd-menus"
PACKAGES = ["numpy", "pillow", "xxhash"]
# For when pip can't be used or can't reach the internet: the same files from PyPI, for 64-bit Windows, with the SHA-256 that PyPI gives for them.
# ncnn is the upscaler's engine on the processor, for when no graphics card can do it.
WHEELS = {
    (3, 11): {
        "numpy": ("2.4.6", "1e254a00cdf42b1e4d5b3d68d33af63268d41340d8885df2ab6470f2e1500147"),
        "pillow": ("13.0.0", "d7710eb676e9bb68965cb045be0d333b4c0d7f9dfbaa7fbf121385b1588683d3"),
        "xxhash": ("4.1.0", "306a5538aa1152a3c411ebcce31a824721159495f391290ddcfa5b3f07c051a5"),
        "ncnn": ("1.0.20261020", "2b7af908b1a30e2b15f90a9b35762aaf4a822bd6885d52263b7ac3414ff697b4"),
    },
    (3, 12): {
        "numpy": ("2.6.0", "ab5d5c7f89194f1d0dc7c3595ec2394e47e3ff2633d954393bf2a2de84e209e4"),
        "pillow": ("13.0.0", "ff3fe9eb621fbb9db4c4be33ab946f6bac5f98ab50ca8d3260503653656c961b"),
        "xxhash": ("4.1.0", "0e687251ab499b3e6efaa0ed18e65a577d805ee59d7ac5347716489f6972b7ac"),
        "ncnn": ("1.0.20261020", "ea2b804ace61e77e6aedbbb165bf9856ac7aff6c383712dcd53b2914b639d392"),
    },
    (3, 13): {
        "numpy": ("2.6.0", "7fb5108428ca11eee17d8323ffaa75a9e3b27dcf5a24d59195eaecbbc7a7a6a3"),
        "pillow": ("13.0.0", "9dda0788a9932776a75d8bcc020076edc308ce2508b51f6739a45e3158b3fc42"),
        "xxhash": ("4.1.0", "3cb7f59ea87872554c5484afc43a7c1e6c5295f4b53e76a4bfffcf72b4a67877"),
        "ncnn": ("1.0.20261020", "6d7a6572d289d508f03f0fa490a2c6702f6d4efac56ead2d1c454a6d1e3e68c9"),
    },
    (3, 14): {
        "numpy": ("2.6.0", "5b527e3b2b601d6c9cd38ff18bdc06c8a78f22d79f2c691044d0e21302c57774"),
        "pillow": ("13.0.0", "f7cbb7a64e7ec664775195e4f81923bc8a93d9451b963f844e59118f63147a7a"),
        "xxhash": ("4.1.0", "095611209c1c5c92146a771da197cc72a71b3479cfd763aaa5ec719a29568d89"),
        "ncnn": ("1.0.20261020", "33820e5c5f5c7023ddc547c33c17884eca73f2915e7d8b34899d98016abe5474"),
    },
    (3, 15): {
        "numpy": ("2.6.0", "002ad0765dbfce4f8e3320583656825fd1c20e436d4988ee4d23a9cdf6d61a7f"),
        "pillow": ("13.0.0", "d4737f50d23ddd11d6685faacbb9252887dde0bc7997127757247983d74399d6"),
        "xxhash": ("4.1.0", "9dad8d4150c07f84633c542078e9eb8a1525d22cafab3e514b5d48afc0a1f80c"),
        "ncnn": ("1.0.20261020", "88b831ae1208a70cfbbc2003933619c65cd8ccca5dc6bd31872fe525ac29a975"),
    },
}

WHEEL_URL = "https://files.pythonhosted.org/packages/cp{py}/{first}/{name}/{file}"

UPSCALER = {
    "win32": ("realesrgan-ncnn-vulkan-20220424-windows.zip", "abc02804e17982a3be33675e4d471e91ea374e65b70167abc09e31acb412802d"),
    "linux": ("realesrgan-ncnn-vulkan-20220424-ubuntu.zip", "e5aa6eb131234b87c0c51f82b89390f5e3e642b7b70f2b9bbe95b6a285a40c96"),
}
URL = "https://github.com/xinntao/Real-ESRGAN/releases/download/v0.2.5.0/"
# The one for photos. The one for drawn art (realesrgan-x4plus-anime) makes these painted faces into cartoons and changes the eyes.
MODEL = "realesrgan-x4plus"
# About 15 times faster and nearly as good, once hold_to() has been over it: for cards that would need hours, and for the processor.
QUICK_MODEL = "realesr-animevideov3"
AI_SCALE = 4
LONG = 45 * 60  # seconds that the best way may need for all of it. It's judged after one small picture, or this many seconds of it:
MEASURE = 15
SURE = 5  # seconds of measuring that such a judgement needs at least: a fast card goes on with the best way until it has them
STUCK = 90  # seconds without a sign of life from the upscaler: it says something after each part, which takes a second or two
NO_PART = 60  # seconds: a card that hasn't done a single part of its first small picture by then is too slow for the best way
FIRST_SIGN = 3 * 60  # and until the first one, as a graphics driver may have to get ready for a new program
ASLEEP = 20  # seconds that this itself stood still: the PC slept, or Windows held everything up. That's no fault of the graphics card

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
OTHER_PYTHON = 3  # how it ends when this Python can't be used: the game then tries the next one it has found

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
# Many small ones first, so that there's soon something to see. The paintings are few, but half of the work.
ORDER = ["menus", "character select", "character select animations", "fight screen", "fight screen animations", "start screen", "win and end screens",
         "Super Art names", "character portraits", "main menu characters"]
LEFT_ALONE = "left-as-they-are.txt"
UNFINISHED = "unfinished.txt"  # there until all are made: menu/hd_pictures.cpp shows those that are, and goes on with the rest
MADE = "made.txt"  # the names of the pictures that are ours, so that menu/hd_files.cpp deletes no others
SMALLEST = 17  # The console keeps smaller pictures in another way, and nothing's to be won with them.


PROGRESS = None  # a file for the game's own menu, which starts this with --progress: src/menu/hd_pictures.cpp
LOG = ROOT / "logs" / "hd-menus.log"


def clean(text):
    """Without what tells who the player is: this goes into the report that they can send to a friend."""
    text = re.sub(r"://[^/@\s]+@", "://", text)  # a proxy's name and password
    for name, value in (("(home)", str(Path.home())), ("(home)", os.environ.get("USERPROFILE", ""))):
        if len(value) > 3:
            text = re.sub(re.escape(value).replace(r"\\", r"\\+"), name, text, flags=re.IGNORECASE)
    try:
        user = getpass.getuser()
    except Exception:
        user = ""
    for name, value in (("(user)", user), ("(pc)", platform.node())):
        if len(value) > 2:
            text = re.sub(r"(?<!\w)" + re.escape(value) + r"(?!\w)", name, text, flags=re.IGNORECASE)
    return re.sub(r"(?<![\d.])(?:(?:25[0-5]|2[0-4]\d|1?\d?\d)\.){3}(?:25[0-5]|2[0-4]\d|1?\d?\d)(?![\d.])", "(address)", text)


def note(text):
    """Into the log, at once, so that it's there however this ends."""
    try:
        with LOG.open("a", encoding="utf-8", errors="replace") as log:
            log.write(time.strftime("%H:%M:%S ") + clean(str(text)).rstrip() + "\n")
    except OSError:
        pass


def start_log():
    global LOG
    for LOG in (LOG, ROOT / "data" / LOG.name):  # the game looks in both for its report
        try:
            LOG.parent.mkdir(exist_ok=True)
            if LOG.exists():
                LOG.replace(LOG.with_name("hd-menus-before.log"))
            LOG.touch()
            break
        except OSError:
            continue
    note(time.strftime("%Y-%m-%d, HD pictures, version ") + str(VERSION))
    note(f"{platform.platform()} {platform.machine()}, {os.cpu_count()} processor threads")
    kind = "Store" if "WindowsApps" in sys.executable or "WindowsApps" in sys.base_prefix else "ordinary"
    note(f"Python {platform.python_version()}, {64 if sys.maxsize > 2**32 else 32} bits, {kind}: {sys.executable}")
    note(f"Folder: {ROOT}" + (" (OneDrive)" if "onedrive" in str(ROOT).lower() else "") + f", {len(str(ROOT))} letters")
    if kind == "Store" and under_appdata(ROOT, os.environ):
        note("The Store's Python writes files under AppData into a folder of its own, where the game doesn't find them")
    if sys.platform == "win32":
        note("vulkan-1.dll is " + ("there" if has_vulkan() else "missing"))


def under_appdata(folder, surroundings):
    """Windows gives a Python from the Microsoft Store its own copy of these folders to write in."""
    folder = str(folder).lower().replace("/", "\\") + "\\"
    return any(place and folder.startswith(place.lower().rstrip("\\") + "\\") for place in map(surroundings.get, ("LOCALAPPDATA", "APPDATA")))


def tell(state, done=0, total=0, text="", help="", part=""):
    """state: busy, done or failed; help: which button may help; part: of all the work, in thousandths. A whole new file each time, so that it's
    never read half."""
    if PROGRESS:
        fresh = PROGRESS.with_suffix(".part")
        for _ in range(20):
            try:
                fresh.write_text(f"{state}\n{done}\n{total}\n{text}\n{help}\n{part}\n", encoding="utf-8")
                fresh.replace(PROGRESS)
                return
            except OSError:  # it's being read just now, or looked at by an antivirus
                time.sleep(0.05)


def stop(text, help="", code=1):
    print("\n" + text)
    note("STOPPED: " + text)
    tell("failed", text=text, help=help)
    sys.exit(code)


def clear_away(folder):
    """As far as it goes: a program that still runs or an antivirus can hold files in it. So nothing here may need a folder to be gone."""
    if not folder.exists():
        return
    for path in [folder, *folder.rglob("*")]:
        try:
            path.chmod(0o755 if path.is_dir() else 0o644)  # files that were made read-only can't be removed on Windows
        except OSError:
            pass
    shutil.rmtree(folder, ignore_errors=True)


def unused(folder):
    """A name next to it that nothing has yet."""
    return folder.with_name(f"{folder.name}-{os.getpid()}-{time.time_ns() // 1000}")


def find_tools():
    """The folder for the tools, or another one when Windows doesn't let us write there, as on a PC where a removed one was still in use."""
    global TOOLS
    for TOOLS in (TOOLS, ROOT / "data" / "hd-tools"):
        try:
            trial = unused(TOOLS / "trial")
            trial.mkdir(parents=True)
            trial.rmdir()
            return
        except OSError as error:
            note(f"{TOOLS.name} can't be used: {error}")
    raise PermissionError("no folder for the tools")


def swap(fresh, path):
    """A finished file in place of the old one. Antivirus, OneDrive and the game may hold it for a moment."""
    for left in range(20, -1, -1):
        try:
            return fresh.replace(path)
        except PermissionError:
            if not left:
                raise
            time.sleep(0.25)


# ---- Downloads ----

class NotFetched(Exception):
    pass


class Changed(NotFetched):
    """It arrived, but it's something else."""


def curl_program():
    """Part of Windows since 2018. It asks Windows itself which certificates to trust, which gets root certificates that a new PC doesn't have yet."""
    if sys.platform != "win32":
        return shutil.which("curl")
    program = Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "curl.exe"
    return str(program) if program.exists() else None


def by_python(url, part, show):
    have = part.stat().st_size if part.exists() else 0
    request = urllib.request.Request(url, headers={"User-Agent": "hd-menus", **({"Range": f"bytes={have}-"} if have else {})})
    with urllib.request.urlopen(request, timeout=30) as answer:
        goes_on = answer.status == 206 and answer.headers.get("Content-Range", "").startswith(f"bytes {have}-")
        have = have if goes_on else 0
        size = answer.headers.get("Content-Length")
        whole = have + int(size) if size else 0
        with part.open("ab" if goes_on else "wb") as file:
            while data := answer.read(1 << 16):
                file.write(data)
                have += len(data)
                show(have)
        if have < whole:
            raise OSError(f"the connection was cut after {have} of {whole} bytes")


def by_curl(url, part, show):
    command = [curl_program(), "--location", "--fail", "--silent", "--show-error", "--connect-timeout", "30", "--speed-limit", "1000",
               "--speed-time", "45", "--continue-at", "-", "--output", str(part)]
    proxy = urllib.request.getproxies().get("https")
    if proxy:
        command += ["--proxy", proxy]
    process = subprocess.Popen([*command, url], stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True,
                               errors="replace")
    try:
        while process.poll() is None:
            time.sleep(0.3)
            if part.exists():
                show(part.stat().st_size)
        problem = process.stderr.read()
    finally:
        process.kill()
        process.stderr.close()
    if process.returncode:
        if process.returncode == 33:  # the other side can't go on in the middle
            part.unlink(missing_ok=True)
        raise OSError(f"curl ended with {process.returncode}: {problem.strip()}")


def digest(path):
    found = hashlib.sha256()
    with path.open("rb") as file:
        while data := file.read(1 << 20):
            found.update(data)
    return found.hexdigest()


def fetch(url, path, wanted, name):
    """Goes on where it was cut, also the next time. Python's own way and curl take turns, as one often works where the other doesn't."""
    path.parent.mkdir(parents=True, exist_ok=True)
    part = path.with_name(path.name + ".part")
    last = [0.0]

    def show(have):
        if time.monotonic() - last[0] > 0.5:
            last[0] = time.monotonic()
            tell("busy", text=f"Downloading {name}: {have / 1e6:.0f} MB so far")

    ways = [by_python, by_curl] if curl_program() else [by_python]
    fails, wrong, turn = 0, 0, 0
    while fails < 6 and turn < 40:
        way = ways[turn % len(ways)]
        turn += 1
        before = part.stat().st_size if part.exists() else 0
        problem = ""
        try:
            way(url, part, show)
        except Exception as error:
            if getattr(error, "errno", None) == errno.ENOSPC or getattr(error, "winerror", None) == 112:
                raise
            problem = f"{type(error).__name__}: {error}"
        size = part.stat().st_size if part.exists() else 0
        if size and digest(part) == wanted:
            note(f"downloaded {path.name}, {size} bytes")
            swap(part, path)
            return path
        note(f"{path.name}, {way.__name__}: {problem or 'another file came'}; {size} bytes so far")
        if not problem or re.search(r"\b416\b", problem):  # whole, but not the right one: from the start again
            part.unlink(missing_ok=True)
            wrong += 1
            if wrong == 3:
                raise Changed(f"{path.name} isn't the file it should be")
        fails = 0 if size > before + 500_000 and problem else fails + 1
        if fails:
            time.sleep(min(2 ** fails, 15))
    raise NotFetched(f"{path.name}: {problem}")


OTHER_NET = ("Something on this internet connection changes downloads: a sign-in page, an antivirus, or a school or work network. "
             "Try another one, such as your phone's hotspot.")


# ---- What's needed: three Python packages, and the upscaler ----

def python_folders(end=""):
    """Those with packages for this Python. A second one is there when the first was broken and couldn't be removed."""
    first = TOOLS / f"python{sys.version_info.major}{sys.version_info.minor}{end}"
    return [first, *(first.with_name(f"{first.name}-{number}") for number in range(2, 20))]


def watched(command, words, limit=900):
    """Runs a program that says nothing itself for minutes, and lets the menu and the log see that it's still at it. Its end and what went wrong."""
    begun = noted = time.monotonic()
    process = subprocess.Popen(command, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.PIPE, text=True, errors="replace")
    try:
        while True:
            try:
                return process, process.communicate(timeout=1)[1]
            except subprocess.TimeoutExpired:
                now = time.monotonic()
            if now - begun > 3:
                tell("busy", text=f"{words}, {now - begun:.0f} seconds so far")
            if now - noted > 30:
                noted = now
                note(f"{words}, {now - begun:.0f} seconds so far")
            if now - begun > limit:
                raise subprocess.TimeoutExpired(command, limit)
    finally:
        if process.poll() is None:
            end(process)


def works(folder, code):
    """In a Python of its own, as a package that fails half way can't be tried again in the same one."""
    try:
        done, words = watched([sys.executable, "-c", "import sys; sys.path.insert(0, sys.argv[1]); " + code, str(folder)],
                              "Checking the Python packages", 300)
    except subprocess.TimeoutExpired:
        note("trying the packages took too long")
        return False
    if done.returncode:
        note("packages: " + (words.strip().splitlines() or [f"ended with {done.returncode}"])[-1])
    return done.returncode == 0


def pinned():
    """The table's packages for this Python, or none."""
    if sysconfig.get_platform() != "win-amd64" or sysconfig.get_config_var("Py_GIL_DISABLED"):
        return {}
    return WHEELS.get(sys.version_info[:2], {})


def by_pip(names, folder):
    try:
        done, words = watched([sys.executable, "-m", "pip", "install", "--quiet", "--disable-pip-version-check", "--only-binary=:all:", "--no-input",
                               "--no-deps", "--retries", "2", "--timeout", "30", "--target", str(folder), *names], "Downloading Python packages")
    except subprocess.TimeoutExpired:
        note("pip took too long")
        return False
    if done.returncode:
        note("pip:\n" + "\n".join(words.strip().splitlines()[-12:]))
        if not pinned() and re.search("Retrying|ConnectionError|SSLError|timed out", words):
            raise NotFetched("pip can't reach the internet")
    return done.returncode == 0


def by_hand(names, folder):
    """A wheel is a zip file with the package in it."""
    py = f"{sys.version_info.major}{sys.version_info.minor}"
    for each in names:
        name = each.partition("==")[0]
        version, wanted = pinned()[name]
        file = f"{name}-{version}-cp{py}-cp{py}-win_amd64.whl"
        path = fetch(WHEEL_URL.format(py=py, first=name[0], name=name, file=file), TOOLS / "downloads" / file, wanted, "Python packages")
        with zipfile.ZipFile(path) as archive:
            archive.extractall(folder)
    return True


def install(names, folders, code):
    """Puts the packages in a folder of their own, so nothing of the player's Python changes. Nothing comes back if this Python can't have them."""
    for folder in folders:
        if folder.exists() and works(folder, code):
            return folder
    fresh = unused(folders[0])
    for way in [by_pip, by_hand] if pinned() else [by_pip]:
        note(f"getting {', '.join(names)}: {way.__name__}")
        if way(names, fresh) and works(fresh, code):
            clear_away(folders[0])
            place = next(folder for folder in folders if not folder.exists())
            try:
                swap(fresh, place)
            except PermissionError:  # antivirus still looks through it; reading it is no trouble
                note(f"{fresh.name} can't be renamed, so it's copied")
                try:
                    shutil.copytree(fresh, place)
                except OSError as error:
                    note(f"nor copied: {error}")
                    clear_away(place)
                    return fresh
            clear_away(TOOLS / "downloads")
            return place
        clear_away(fresh)
        fresh = unused(folders[0])
    return None


def note_packages():
    """Which ones are really in use, and from where."""
    import numpy
    import PIL
    import xxhash
    for name, module, version in (("numpy", numpy, numpy.__version__), ("pillow", PIL, PIL.__version__), ("xxhash", xxhash, xxhash.VERSION)):
        note(f"package {name} {version}, from {Path(module.__file__).parent.parent}")


def get_packages():
    # All of it is tried in another Python first. In this one, a folder that isn't there yet would be remembered as having nothing, and the
    # packages that pip puts there a moment later would never be found: "No module named 'xxhash'", each time that this ran on a new PC.
    tell("busy", text="Checking the Python packages")
    folders, code = python_folders(), "import numpy, xxhash; from PIL import Image; numpy.zeros(4).sum()"
    folder = next((folder for folder in folders if folder.exists() and works(folder, code)), None)
    if not folder and works(folders[0], code):  # they're part of the player's Python
        return
    if not folder:
        print("Getting three Python packages (once)...")
        tell("busy", text="Downloading three Python packages")
        try:
            folder = install(PACKAGES, folders, code)
        except Changed:
            stop(OTHER_NET)
        except NotFetched:
            stop("The Python packages couldn't be downloaded. Check the internet connection and try again: it goes on where it was.")
        if not folder:
            stop(f"Python {platform.python_version()} on this PC can't have what's needed. Install Python 3.13 (64-bit) from python.org, "
                 "then try again.", "python", OTHER_PYTHON)
    sys.path.insert(0, str(folder))


def get_ncnn():
    """For the processor. Nothing when it can't be had. What it names as needed too is only for its examples."""
    try:
        return install(["ncnn==" + WHEELS[3, 13]["ncnn"][0]], python_folders("-ncnn"), "import ncnn")
    except (NotFetched, OSError) as error:
        note(error)
        return None


def upscaler_files(folder):
    models = [folder / "models" / f"{name}.{end}" for name in (MODEL, f"{QUICK_MODEL}-x{AI_SCALE}") for end in ("param", "bin")]
    return folder / ("realesrgan-ncnn-vulkan.exe" if sys.platform == "win32" else "realesrgan-ncnn-vulkan"), models


def get_upscaler():
    if sys.platform not in UPSCALER:
        stop("This works on Windows and Linux only.")
    name, wanted = UPSCALER[sys.platform]
    for folder in TOOLS.glob("realesrgan*"):
        program, models = upscaler_files(folder)
        if (folder / "complete").exists() and program.exists() and all(path.exists() for path in models):
            return program
    print("Getting the AI upscaler, Real-ESRGAN (about 45 MB, once)...")
    tell("busy", text="Downloading the AI upscaler (45 MB)")
    # One that the player downloaded with the browser is as good.
    path = next((path for place in (TOOLS, Path.home() / "Downloads") for path in (place / name,) if path.exists() and digest(path) == wanted), None)
    if path:
        note(f"the upscaler was there: {path}")
    else:
        try:
            path = fetch(URL + name, TOOLS / name, wanted, "the AI upscaler (45 MB)")
        except Changed:
            stop(OTHER_NET)
        except NotFetched as error:
            note(error)
            stop("The AI upscaler couldn't be downloaded. Try again: it goes on where it was. Or press Download with browser, "
                 "leave the file in your Downloads folder, and then try again.", "upscaler")
    for folder in TOOLS.glob("realesrgan*"):
        if folder.is_dir():
            clear_away(folder)
    folder = TOOLS / "realesrgan"
    if folder.exists():  # an upscaler that still runs from there
        folder = unused(folder)
        note("the old upscaler's folder is in use, so there's a second one")
    program, _ = upscaler_files(folder)
    folder.mkdir(parents=True)
    with zipfile.ZipFile(path) as archive:
        for entry in archive.namelist():
            if entry.startswith("models/") or entry.startswith("vcomp") or entry == program.name:
                archive.extract(entry, folder)
    if path.parent == TOOLS:
        path.unlink(missing_ok=True)
    if program.exists():
        program.chmod(0o755)
        (folder / "complete").touch()
    else:  # the models alone are enough for the processor
        note("the upscaler's program was taken away at once: an antivirus")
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
    swap(fresh, path)


# ---- The upscaler: from the best way to one that always works ----

def has_vulkan():
    return (Path(os.environ.get("SystemRoot", r"C:\Windows")) / "System32" / "vulkan-1.dll").exists()


def seems_right(small, large):
    """Some graphics cards give black or broken pictures and no error. Made small again, it has to be about the original."""
    import numpy as np
    from PIL import Image
    try:
        with Image.open(large) as picture:
            if picture.size != (small.shape[1] * AI_SCALE, small.shape[0] * AI_SCALE):
                return False
            after = np.asarray(picture.convert("RGB").reduce(8 * AI_SCALE), np.float32)
    except Exception as error:  # cut off in the middle
        note(f"{large.name}: {error}")
        return False
    before = np.asarray(Image.fromarray(small).reduce(8), np.float32)
    wrong = np.abs(before - after).max(2)
    return wrong.mean() < 25 and (wrong > 90).mean() < 0.05


def whole_png(path):
    """Is it written to its end?"""
    try:
        with path.open("rb") as file:
            file.seek(-8, os.SEEK_END)
            return file.read(4) == b"IEND"
    except OSError:  # too short, or the upscaler still has it to itself
        return False


def end(process):
    """A graphics driver that hangs can keep Windows from ending a program, so this mustn't wait for ever."""
    process.kill()
    try:
        process.wait(20)
    except subprocess.TimeoutExpired:
        note("Windows can't end the upscaler; it's left alone. A restart of the PC helps.")


class Upscaler:
    def __init__(self, program, gpu, memory, best, quick):
        self.program, self.models, self.best = program, program.parent / "models", best
        self.left = 0  # dots still to do, for how long it will take
        self.spent, self.did = 0.0, 0.0  # seconds and dots of the best way, without its start
        self.pause = 0.0  # its longest silence in that. One doesn't count, as Windows or an antivirus can hold anything up for a moment
        self.cards, self.tried = [], {}  # the numbers of the graphics cards, and how fast those are that were tried
        self.speed = 0.0  # dots a second, of what runs now
        self.trial = not quick and not best  # until it's known how fast the card is
        self.fixed = gpu is not None
        self.quicker = False
        self.news = ""  # for the menu: what was decided, and why
        self.stuck = collections.Counter()  # how often, for each card
        self.cards_seen, self.ncnn = False, None
        self.woke, self.naps = -1e9, 0  # when the PC last woke up, and how often a way was started again for that
        # (graphics card, model, size of the parts it's cut into). None: the upscaler picks the card, 0: it picks the size. The parts are what needs
        # memory, and a part that takes over two seconds makes Windows think that the card hangs.
        # A small card has the running game in it too, which leaves perhaps half, so there they're small from the start.
        parts = [64] if 0 < memory < 3000 else [100, 64] if 0 < memory < 7000 else [0, 64]
        self.ways = [] if quick else [(gpu, MODEL, size) for size in parts]
        # The quick one needs far less memory for the same part, and larger ones have less overlap to do twice.
        parts = [100, 64, 32] if 0 < memory < 3000 else [200, 100, 64, 32] if 0 < memory < 7000 else [0, 64, 32]
        self.ways += [(gpu, QUICK_MODEL, size) for size in parts]
        if not program.exists() or sys.platform == "win32" and not has_vulkan():
            note("no graphics card can be used: " + ("no Vulkan" if program.exists() else "the program is gone"))
            self.ways = []
        self.ways.append("processor")
        self.dead = set()
        self.at = self.ways[0]

    @staticmethod
    def words(way):
        if way == "processor":
            return "the processor"
        return f"{'the upscaler picks the card' if way[0] is None else f'card {way[0]}'}, {way[1]}, parts {way[2] or 'auto'}"

    def alive(self, after=None):
        rest = self.ways[self.ways.index(after) + 1:] if after else self.ways
        return next((way for way in rest if way not in self.dead), None)

    def see_cards(self, text):
        """The upscaler lists them as it starts: [0 NVIDIA Quadro T1000]  queueC=... The others are tried before the processor."""
        cards = dict(re.findall(r"^\[(\d+) (.+?)\]  queueC", text, re.MULTILINE))
        if not cards or self.cards_seen:
            return
        self.cards_seen = True
        self.cards = [int(number) for number, name in cards.items() if not re.search("llvmpipe|Basic Render|SwiftShader", name)]
        note("graphics cards: " + ", ".join(f"{number} {name}" for number, name in cards.items()))
        if len(cards) > 1:
            place = self.ways.index("processor")
            self.ways[place:place] = [(int(number), QUICK_MODEL, size) for number in cards for size in (64, 32)]

    def command(self, way, folder, out):
        if way == "processor":
            places = map(str, (folder, out, self.models, self.ncnn, sys.path[0]))
            return [sys.executable, str(Path(__file__).resolve()), "--processor", *places]
        gpu, model, size = way
        command = [str(self.program), "-i", str(folder), "-o", str(out), "-n", model, "-s", str(AI_SCALE), "-f", "png", "-m", str(self.models)]
        if gpu is not None:
            command += ["-g", str(gpu)]
        if size:
            command += ["-t", str(size), "-j", "1:1:1"]  # and one picture at a time
        return command

    def too_long(self, seconds, times=1):
        """Would the best way take too long for all that's left? Not before it was measured for so many seconds."""
        spent = self.spent - self.pause
        return not self.best and spent > seconds and self.left * spent > times * LONG * self.did

    def slow(self, way):
        """The best way would take too long on this card. In a laptop with two that can be the wrong one: then the others are tried before that's
        said. Which one the upscaler has picked by itself isn't known, so it may be tried twice."""
        self.tried[way[0]] = self.did / max(self.spent - self.pause, 0.1)
        self.dead |= {each for each in self.ways if each != "processor" and each[0] == way[0] and each[1] == MODEL}
        other = next((number for number in self.cards if number not in self.tried), None)
        if self.trial and len(self.cards) > 1 and not self.fixed and other is not None:
            note(f"slow: {self.tried[way[0]]:.0f} dots a second. The PC has another graphics card, so that's tried first")
            self.ways.insert(self.ways.index(way) + 1, (other, MODEL, way[2]))
            self.spent = self.did = self.pause = 0.0
            return
        self.use_quicker()
        fastest = max(self.tried, key=self.tried.get)
        if fastest is not None and self.tried[fastest] > 1.3 * self.tried.get(None, 0):
            sizes = [each[2] for each in self.ways if each[1] == QUICK_MODEL and each[0] is None]
            place = self.ways.index(way) + 1
            self.ways[place:place] = [(fastest, QUICK_MODEL, size) for size in sizes if (fastest, QUICK_MODEL, size) not in self.dead]

    def use_quicker(self):
        self.trial = False
        hours = self.left * self.spent / max(self.did, 1) / 3600
        note((f"the best way did {self.did / 1000:.0f} thousand dots in {self.spent:.0f} seconds, so all of it would take {hours:.1f} hours"
              if self.did else "the best way got nowhere in a minute") + ". Your graphics card is slow for this: using the quicker way")
        print("  Your graphics card is slow for this: using the quicker way.", flush=True)
        self.dead |= {each for each in self.ways if each[1] == MODEL}
        self.quicker = True
        self.news = "Your graphics card is slow for this: using the quicker way."

    def run(self, way, folder, out, dots, arrived, show):
        """Returns what went wrong, or nothing. Each picture goes to arrived() as soon as it's there, in a second thread, while the upscaler makes the
        next one: so that costs little time, the menu's bar goes on, and a stop loses only what's in the works."""
        words = folder.with_name("words.txt")
        # Small programs that sit between Vulkan and the card: in laptops with two cards they may show only one, and OBS records.
        surroundings = {**os.environ, "DISABLE_LAYER_NV_OPTIMUS_1": "1", "DISABLE_LAYER_AMD_SWITCHABLE_GRAPHICS_1": "1",
                        "DISABLE_VULKAN_OBS_CAPTURE": "1"}
        begun = life = time.monotonic()
        text, problem, percent, first, tick = "", "", 0.0, None, begun
        seen, results = set(), []
        spent, did, sign = self.spent, self.did, 0.0
        self.speed = 0.0
        # A file and no pipe, which could fill up and hold the upscaler
        with words.open("wb") as file, ThreadPoolExecutor(1) as second:
            try:
                process = subprocess.Popen(self.command(way, folder, out), stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=file,
                                           env=surroundings)
            except OSError as error:
                return f"couldn't start: {error}"
            try:
                while True:
                    ended = process.poll() is not None
                    now = time.monotonic()
                    if now - tick > ASLEEP:
                        # The time that all of it stood still doesn't count: else the card would seem stuck or slow, and the rest would be
                        # made in a worse way.
                        gap = now - tick
                        note(f"nothing ran for {gap:.0f} seconds: the PC slept. That time doesn't count")
                        begun, life, sign, self.woke = begun + gap, now, sign + gap, now
                        first = (first[0] + gap, first[1]) if first else None
                    tick = now
                    fresh = words.read_bytes().decode("utf-8", errors="replace")[len(text):]
                    text += fresh
                    there = [path for path in sorted(out.iterdir()) if path.name in dots and path.name not in seen and (ended or whole_png(path))]
                    if signs := re.findall(r"^([\d.,]+)%", fresh, re.MULTILINE):
                        percent = min(float(signs[-1].replace(",", ".")), 100) / 100
                    if fresh or there:
                        life = now
                        rest = [size for name, size in dots.items() if name not in seen and out / name not in there]
                        made = sum(dots.values()) - sum(rest) + (percent * sum(rest) / len(rest) if rest and not there else 0)
                        if first is None:
                            first = (now, made) if signs else None
                        elif now > first[0]:
                            self.speed = max(made - first[1], 0) / (now - first[0])
                            if way[1] == MODEL:
                                self.pause = max(self.pause, now - sign)
                                self.spent, self.did = spent + now - first[0], did + max(made - first[1], 0)
                        sign = now
                    for path in there:
                        seen.add(path.name)
                        percent = 0.0
                        results.append(second.submit(arrived, path))
                    done = [each.result() for each in results if each.done()]
                    if len(done) >= 3 and not any(done):
                        problem = "it only makes black or broken pictures"
                        break
                    show(percent, 0 if ended else now - life)
                    if not wanted_still():
                        note("the game ended, or the player stopped it")
                        sys.exit(1)
                    if failed := re.search(r"vk\w+ failed.*|.*[Dd]evice.?[Ll]ost.*", text):  # what comes after that is black
                        problem = failed[0].strip() + (" / invalid gpu" if "invalid gpu" in text else "")
                        if now - self.woke < 120 and self.naps < 3:  # a card that was switched off forgets what it was at
                            self.naps += 1
                            problem = "asleep: " + problem
                        break
                    if ended:
                        if len(done) == len(results) and not there:
                            break
                        time.sleep(0.1)
                        continue
                    if way[1] == MODEL and self.trial and not first and now - begun > NO_PART:
                        problem = "slow"
                        break
                    if now - life > (STUCK if first else FIRST_SIGN * (3 if self.best else 1)):
                        problem = f"stuck: no sign of life for {now - life:.0f} seconds"
                        break
                    if way[1] == MODEL and self.too_long(*((MEASURE,) if self.trial else (60, 1.5))):
                        problem = "slow"
                        break
                    time.sleep(0.1)
            finally:
                end(process)
            for each in results:
                each.result()
        self.see_cards(text)
        if problem:
            return problem
        lines = [line for line in text.splitlines() if line.strip() and not re.match(r"[\d.,]+%|\[\d+ ", line)]
        if process.returncode or lines:
            return f"ended with {(process.returncode or 0) & 0xFFFFFFFF:#x}. " + " / ".join(lines[-6:])
        return ""

    def upscale(self, folder, sources, ready, show):
        """All pictures of the folder, 4 times larger: ready() gets each one's name and file. Those that a way can't do go to the next one."""
        todo = dict(sources)
        dots = {name: small.shape[0] * small.shape[1] for name, small in sources.items()}
        way, good_way, whole = self.at, None, len(todo)
        for number in range(1000):
            if way == "processor":
                if self.ncnn is None:
                    tell("busy", text="Downloading what the processor needs")
                    self.ncnn = get_ncnn()
                if not self.ncnn:
                    break
            tried = folder.with_name(f"try{number}")
            tried.mkdir()
            broken, good = [], []

            def arrived(path):
                name = path.name
                if not seems_right(todo[name], path):
                    broken.append(name)
                    return False
                good.append(name)
                ready(name, path)
                return True

            note(f"starting on {len(todo)} files, {sum(dots[name] for name in todo) / 1e6:.2f} million dots: {self.words(way)}")
            problem = self.run(way, folder, tried, {name: dots[name] for name in todo}, arrived, show)
            for name in good:
                (folder / name).unlink()
                del todo[name]
            shutil.rmtree(tried, ignore_errors=True)
            if good and (good_way is None or way != "processor"):
                good_way = way
            if way[1] == MODEL and self.trial and problem != "slow" and self.spent - self.pause > SURE:
                if self.too_long(SURE):
                    problem = "slow"
                else:
                    self.trial = False
                    note(f"{self.did / (self.spent - self.pause) / 1000:.0f} thousand dots a second: fast enough for the best way")
            if problem == "slow":
                self.slow(way)
            if not todo:
                break
            note(f"{self.words(way)}: {len(good)} good, {len(broken)} broken, {len(todo)} still to do. {problem}")
            if problem.startswith("asleep"):  # the same way once more
                continue
            if way == "processor" and broken and not problem:
                todo.clear()  # no way can do those, so the game's own show: make()
                break
            card = {each for each in self.ways if each != "processor" and each[0] == way[0]}
            if problem.startswith("stuck") and way != "processor":
                self.stuck[way[0]] += 1
                # Once more with small parts and the quick model, which asks far less of the card
                self.dead |= {way} | {each for each in card if self.stuck[way[0]] > 1 or way[0] is not None or each[1] == MODEL or each[2] != 64}
                self.news = "The graphics card stopped answering, so another way is used."
            elif "invalid gpu" in problem or problem.startswith("couldn't start"):
                self.dead |= card | {way}
                if not way[0] and problem.startswith("couldn't start"):  # it's the program, not the card
                    self.dead |= {each for each in self.ways if each != "processor"}
            elif problem != "slow" and (problem.startswith(("vk", "stuck")) or not good and (problem or len(broken) == whole)):
                self.dead.add(way)
                if "Memory" in problem:
                    self.news = "Too little graphics memory, so smaller pieces are used."
            way = self.alive(way)
            if way is None:
                break
        if todo:
            reason = "An antivirus took away the AI upscaler, realesrgan-ncnn-vulkan.exe" if not self.program.exists() \
                else "The graphics card couldn't make the pictures"
            stop(f"{reason}, and the slower way without it didn't work either. Update the graphics driver, close other games and try again. "
                 "If it stops here again, press Copy report and send it.")
        good_way = good_way or way
        if good_way in self.dead:
            good_way = self.alive(good_way) or self.alive()
        if good_way != self.at:
            note(f"from here on: {self.words(good_way)}")
        self.at = good_way


def processor(folder, out, models, *packages):
    """What the upscaler's program does, on the processor. It has no such way itself."""
    sys.path[:0] = map(str, packages)
    import ncnn
    import numpy as np
    from PIL import Image
    net = ncnn.Net()
    net.opt.num_threads = max(1, (os.cpu_count() or 2) // 2)  # half of them are only halves
    model = models / f"{QUICK_MODEL}-x{AI_SCALE}"
    if net.load_param(f"{model}.param") or net.load_model(f"{model}.bin"):
        sys.exit("the model can't be read")
    part, more = 200, 10  # a little more around each part, so that no seams show
    for path in sorted(folder.iterdir()):
        with Image.open(path) as picture:
            rgb = np.asarray(picture.convert("RGB"), np.float32).transpose(2, 0, 1) / 255
        _, height, width = rgb.shape
        rgb = np.pad(rgb, ((0, 0), (more, more), (more, more)), mode="edge")
        large = np.empty((height * AI_SCALE, width * AI_SCALE, 3), np.uint8)
        for y in range(0, height, part):
            for x in range(0, width, part):
                high, wide = min(part, height - y), min(part, width - x)
                step = net.create_extractor()
                piece = np.ascontiguousarray(rgb[:, y:y + high + 2 * more, x:x + wide + 2 * more])  # ncnn only looks at it, so it has to stay
                step.input("data", ncnn.Mat(piece))
                failed, result = step.extract("output")
                if failed:
                    sys.exit(f"it ended with {failed}")
                edge = more * AI_SCALE
                result = np.array(result)[:, edge:edge + high * AI_SCALE, edge:edge + wide * AI_SCALE]
                large[y * AI_SCALE:(y + high) * AI_SCALE, x * AI_SCALE:(x + wide) * AI_SCALE] = \
                    np.clip(result * 255 + 0.5, 0, 255).astype(np.uint8).transpose(1, 2, 0)
                print(f"{100 * (y * width + x) / (width * height):.0f}%", file=sys.stderr, flush=True)  # a sign of life
        fresh = out.with_name("fresh.png")
        Image.fromarray(large).save(fresh, compress_level=1)
        fresh.replace(out / path.name)


def looks_like_ours(path):
    """As write_dds() writes one: menu/hd_files.cpp asks the same. The player can have put a picture of their own under a name of the game's."""
    try:
        with path.open("rb") as file:
            head = file.read(128)
        if len(head) < 128 or head[:4] != b"DDS ":
            return False
        flags, height, width, kind, bits, red = (struct.unpack_from("<I", head, at)[0] for at in (8, 12, 16, 80, 88, 92))
        return (flags, kind, bits, red) == (0x100F, 0x41, 32, 0xFF) and path.stat().st_size == 128 + width * height * 4
    except OSError:
        return False


STEPS = sorted(((x, y) for x in range(40) for y in range(40)), key=lambda step: (step[0] + step[1], abs(step[0] - step[1])))


def own_size(rgba, taken):
    """The picture in a size that no other one has, a few dots larger where needed, and adds that to `taken`.

    The engine remembers a picture by its place in the game's memory and its size, and not by what's on it. The game uses a place again for
    the next picture, such as an arrow after a button. If the new one had the same size, the engine took the old one from its memory, so
    arrows and buttons swapped now and then. Of the same place and another size, it's a new one. On screen a few dots don't show."""
    import numpy as np
    from PIL import Image
    height, width = rgba.shape[:2]
    size = next((size for x, y in STEPS if (size := (width + x, height + y)) not in taken), (width, height))
    taken.add(size)
    if size == (width, height):
        return rgba
    return np.asarray(Image.fromarray(rgba, "RGBA").resize(size, Image.Resampling.BICUBIC))


def size_of(path):
    with path.open("rb") as file:
        return struct.unpack_from("<II", file.read(20).ljust(20, b"\0"), 12)[::-1]


def all_different(paths):
    """For pictures from an older version, or from one that was stopped before it did this at its end. See own_size()."""
    import numpy as np
    sizes, taken, alike = {path: size_of(path) for path in paths}, set(), []
    for path, size in sizes.items():
        if size in taken:
            alike.append(path)
        taken.add(size)
    for number, path in enumerate(alike):
        if number % 20 == 0:
            tell("busy", number, len(alike), "Getting the pictures ready")
        width, height = sizes[path]
        write_dds(path, own_size(np.frombuffer(path.read_bytes(), np.uint8, offset=128).reshape(height, width, 4), taken))
    if alike:
        note(f"{len(alike)} pictures from before got a size of their own")


def look_through(dumps):
    """All pictures, each once: many menus carry the same ones. Then the names of those in KEPT, and which names the first version gave wrongly."""
    jobs, seen, kept, wrong = [], set(), set(), {}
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
                    wrong[next(iter(fingerprints(data, {}, True)))] = marks[0]
                if title in KEPT:
                    kept.update(marks)
                    continue
                if marks[0] in seen:
                    continue
                seen.update(marks)
                jobs.append((name, title, way, scale, marks, data))
    # The same picture has another name in another menu, and is kept there too.
    return [job for job in jobs if not kept & set(job[4])], kept, wrong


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


def make(jobs, upscaler, textures, taken, portraits, meter):
    """Returns how many couldn't be made."""
    import numpy as np
    from PIL import Image
    clear_away(TOOLS / "work")
    work = unused(TOOLS / "work" / "now")  # a new one each time: an old one may be held by something
    (work / "in").mkdir(parents=True)
    pictures, sources, missed = {}, {}, 0

    def give(name, picture):
        Image.fromarray(picture).save(work / "in" / name)
        sources[name] = picture

    for number, job in enumerate(jobs):
        meter.show(job[0], 0, 0, 0, upscaler, f". Getting {number + 1} of {len(jobs)} ready")
        _, title, way, scale, marks, data = job
        rgba = np.asarray(Image.open(io.BytesIO(data)).convert("RGBA"))
        colour = fill_clear_parts(rgba)
        # Without edges there's nothing to make sharper, and the picture would only take up memory.
        if way == "graphics" and max((edges(colour) * (rgba[..., 3] > 8)).mean(), edges(rgba[..., 3:]).mean()) < 0.002:
            with (MOD / LEFT_ALONE).open("a", encoding="utf-8") as notes:
                notes.writelines(f"{mark} {title}\n" for mark in marks)
            meter.finished(job)
            continue
        give(f"{number}-colour.png", colour)
        shaped = rgba[..., 3].min() != rgba[..., 3].max()
        if shaped:
            give(f"{number}-alpha.png", np.repeat(rgba[..., 3:], 3, 2))
        pictures[number] = (job, rgba, colour, {f"{number}-colour.png"} | ({f"{number}-alpha.png"} if shaped else set()), {})

    def put_together(job, rgba, colour, files, scale):
        size = (rgba.shape[1] * scale, rgba.shape[0] * scale)

        def read(kind, mode):
            path = next((path for name, path in files.items() if name.endswith(f"-{kind}.png")), None)
            if path:
                with Image.open(path) as picture:
                    return np.asarray(picture.convert(mode).resize(size, Image.Resampling.LANCZOS))

        alpha = read("alpha", "L")
        alpha = np.full((size[1], size[0], 1), rgba[0, 0, 3], np.uint8) if alpha is None else alpha[..., None]
        return finish(job[1], job[2], rgba, colour, read("colour", "RGB"), alpha, portraits)

    def ready(name, path):
        """A file from the upscaler. With both, the picture is finished and kept, whatever happens after that."""
        nonlocal missed
        number = int(name.partition("-")[0])
        job, rgba, colour, needed, files = pictures[number]
        kept = work / name  # out of the folder of this try, which goes when the try ends
        try:
            path.replace(kept)
        except OSError:  # the upscaler or an antivirus still has it
            shutil.copyfile(path, kept)
        files[name] = kept
        if set(files) != needed:
            return
        del pictures[number]
        title, scale = job[1], job[3]
        try:
            try:
                made = put_together(job, rgba, colour, files, scale)
            except MemoryError:
                note(f"{title}: not enough memory for {scale} times, so 2 times")
                made = put_together(job, rgba, colour, files, 2)
            with (MOD / MADE).open("a", encoding="utf-8") as names:
                names.writelines(f"{mark}.dds\n" for mark in job[4])
            for mark in job[4]:
                write_dds(textures / f"{mark}.dds", own_size(made, taken))
        except MemoryError:  # the game's own shows, and the next start of this tries again
            note(f"{title}: not enough memory")
            missed += 1
        for file in files.values():
            file.unlink(missing_ok=True)
        meter.finished(job)

    whole = {number: len(needed) for number, (*_, needed, _) in pictures.items()}

    def show(percent, silent):
        """percent: of the file that the upscaler is at"""
        waiting = list(pictures.items())  # the second thread takes them out
        halves = sum(effort(job) * len(files) / whole[number] for number, (job, _, _, _, files) in waiting if files)
        now = waiting[0][1] if waiting else None
        meter.show(jobs[0][0], halves + (percent * effort(now[0]) / len(now[3]) if now else 0), percent, silent, upscaler)

    if pictures:
        upscaler.upscale(work / "in", sources, ready, show)
    for job, *_ in pictures.values():  # no way could do them
        note(f"{job[1]} couldn't be made; the game's own one shows")
        missed += 1
        meter.finished(job)
    shutil.rmtree(work, ignore_errors=True)
    return missed


def effort(job):
    """How much work a picture is, in dots. Each one also takes a moment for itself."""
    return dots_of(job) + 20_000


class Meter:
    """How far all of it is: for the menu every second, and for the log every minute, so that nobody has to guess whether it still works."""

    def __init__(self, jobs, todo):
        self.total, self.done = len(jobs), len(jobs) - len(todo)
        self.whole = max(sum(map(effort, jobs)), 1)
        self.did = self.whole - sum(map(effort, todo))
        self.top, self.told, self.noted = 0.0, 0.0, time.monotonic()
        self.seen = collections.deque()  # (when, how much), of the last minutes
        self.way = None
        self.keep = None  # writes down how many are left, after each one: the game may be closed at any time

    def finished(self, job):
        self.did += effort(job)
        self.done += 1
        if self.keep:
            self.keep(self.total - self.done, self.total)

    def left(self, much, now):
        """Seconds, or nothing when it's too early to tell."""
        self.seen.append((now, much))
        while now - self.seen[0][0] > 180:
            self.seen.popleft()
        when, before = self.seen[0]
        return (self.whole - much) * (now - when) / (much - before) if now - when > 15 and much > before else None

    @staticmethod
    def words(seconds):
        if seconds is None:
            return "working out how long it takes"
        minutes = seconds / 60
        if minutes > 90:
            return f"about {minutes / 60:.0f} hours left"
        return "about 1 minute left" if minutes < 1.5 else f"about {minutes:.0f} minutes left"

    def show(self, name, more, percent, silent, upscaler, waits=""):
        now = time.monotonic()
        if now - self.told < 1:
            return
        self.told = now
        if upscaler.quicker != self.way:  # the speed from before says nothing any more
            self.way = upscaler.quicker
            self.seen.clear()
        self.top = much = max(self.top, min(self.did + more, self.whole))
        left = self.words(self.left(much, now))
        at = f"picture {min(self.done + 1, self.total)} of {self.total} ({name}{f', {100 * percent:.0f}%' if percent else ''})"
        if silent > 10:
            waits = f". Waiting for the graphics card, {silent:.0f} seconds"
        speed = f"{upscaler.speed / 1000:.0f} thousand dots a second, " if upscaler.speed else ""
        tell("busy", self.done, self.total, f"Making {at}, {left}{waits}" + (f". {upscaler.news}" if upscaler.news else ""),
             part=int(1000 * much / self.whole))
        if now - self.noted > 50:
            self.noted = now
            note(f"{100 * much / self.whole:.1f}% of all, {at}, {speed}{left}{waits}")


def batches(jobs):
    """A few at a time, so that the upscaler's start isn't paid for each. A small one comes first and alone: it shows how fast the card is."""
    if not jobs:
        return
    trial = min(jobs, key=lambda job: abs(dots_of(job) - 256 * 256))
    yield [trial]
    batch, dots = [], 0
    for job in sorted((job for job in jobs if job is not trial), key=lambda job: ORDER.index(job[0])):
        if batch and (job[0] != batch[0][0] or len(batch) == 40 or dots + dots_of(job) > 4_000_000):
            yield batch
            batch, dots = [], 0
        batch.append(job)
        dots += dots_of(job)
    if batch:
        yield batch


GAME = None  # the game that started this: its number, and on Windows a handle to wait for its end


def wanted_still():
    """Windows should end this with the game, but on a friend's PC an upscaler went on after it and held its folder."""
    if PROGRESS and (MOD / "stopped.txt").exists():  # menu/hd_pictures.cpp writes it, and takes it away before it starts this
        return False
    if not GAME:
        return True
    if sys.platform == "win32":
        import ctypes
        return ctypes.windll.kernel32.WaitForSingleObject(GAME[1], 0) != 0
    try:
        os.kill(GAME[0], 0)
    except OSError:
        return False
    return True


def is_python(number):
    if sys.platform != "win32":
        try:
            return "python" in Path(f"/proc/{number}/comm").read_text()
        except OSError:
            return False
    import ctypes
    from ctypes import wintypes
    windows = ctypes.WinDLL("kernel32")
    windows.OpenProcess.restype = wintypes.HANDLE
    windows.OpenProcess.argtypes = [wintypes.DWORD, wintypes.BOOL, wintypes.DWORD]
    windows.QueryFullProcessImageNameW.argtypes = [wintypes.HANDLE, wintypes.DWORD, wintypes.LPWSTR, ctypes.POINTER(wintypes.DWORD)]
    windows.CloseHandle.argtypes = [wintypes.HANDLE]
    handle = windows.OpenProcess(0x1000, False, number)  # PROCESS_QUERY_LIMITED_INFORMATION
    if not handle:
        return False
    name, size = ctypes.create_unicode_buffer(1024), wintypes.DWORD(1024)
    known = windows.QueryFullProcessImageNameW(handle, 0, name, ctypes.byref(size))
    windows.CloseHandle(handle)
    return bool(known) and Path(name.value).name.lower().startswith("python")


def one_at_a_time():
    """Two of these would write the same files. The lock goes by itself, however this ends. One that a game left behind is ended."""
    lock, who = (TOOLS / "lock").open("a"), TOOLS / "running.txt"
    for turn in range(40):
        try:
            if sys.platform == "win32":
                import msvcrt
                msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError:
            pass
        else:
            try:
                who.write_text(f"{'game' if PROGRESS else 'window'} {os.getpid()}\n", encoding="utf-8")
            except OSError as error:
                note(f"running.txt can't be written: {error}")
            return lock
        if turn == 0 and PROGRESS:  # the game itself lets only one of its copies get here
            try:
                kind, number = who.read_text(encoding="utf-8").split()
                if kind == "game" and is_python(int(number)):  # the number could be an old one that another program has by now
                    note("one from an earlier game still runs, and is ended")
                    os.kill(int(number), signal.SIGTERM)
            except (OSError, ValueError):
                pass
        time.sleep(0.25)
    stop("They're being made already, in another window. Close that one. If there's none, one from before still runs out of sight: "
         "restart the PC, then try again.")


def quiet_windows():
    """No sleep while this runs, and no message boxes from what it starts: they'd wait behind the game for ever."""
    if sys.platform == "win32":
        import ctypes
        ctypes.windll.kernel32.SetThreadExecutionState(0x80000001)
        ctypes.windll.kernel32.SetErrorMode(0x8003)


def dots_of(job):
    height, width = struct.unpack_from("<II", job[5], 12)
    return height * width


def main():
    parser = argparse.ArgumentParser(description="Makes sharper menu pictures from your own game files.")
    parser.add_argument("--again", action="store_true", help="make them all again")
    parser.add_argument("--only", nargs="*", help="only these, by name")
    parser.add_argument("--gpu", type=int, help="number of the graphics card, if it takes the wrong one")
    parser.add_argument("--best", action="store_true", help="the slow, best way, also when it takes hours")
    parser.add_argument("--quick", action="store_true", help="the quick way from the start")
    parser.add_argument("--processor", nargs="+", type=Path, help=argparse.SUPPRESS)  # this script starts itself with it
    parser.add_argument("--memory", type=int, default=0, help="of the graphics card, in MB")
    parser.add_argument("--game", type=int, help="number of the program to end with")
    parser.add_argument("--progress", type=Path, help="a file to write to how far it is")
    args = parser.parse_args()
    if args.processor:
        return processor(*args.processor)
    global PROGRESS, GAME
    PROGRESS = args.progress
    tell("busy", text="Starting")
    start_log()
    if args.game:
        GAME = (args.game, 0)
        if sys.platform == "win32":
            import ctypes
            GAME = (args.game, ctypes.windll.kernel32.OpenProcess(0x100000, False, args.game))
            if not GAME[1]:
                GAME = None
    find_tools()
    lock = one_at_a_time()  # noqa: F841, held until the end
    if sys.version_info < (3, 9) or sys.maxsize < 2**32:
        stop("The Python on this PC is too old, or the 32-bit one. Install Python 3.13 (64-bit) from python.org, then try again.", "python",
             OTHER_PYTHON)
    quiet_windows()
    if not (ROOT / "assets" / "zip" / SETS[0][1]).exists():  # before anything is downloaded
        stop("The game's files aren't in the assets folder yet. Run Setup.bat first.")
    get_packages()
    note_packages()
    program = get_upscaler()
    dumps = read_dumps()
    MOD.mkdir(parents=True, exist_ok=True)
    (MOD / "mod.toml").write_text('name = "HD menus"\nversion = "1"\nauthor = "made on this PC"\n'
                                  'description = "Menu pictures, upscaled by AI from your own game files"\n', encoding="utf-8")
    textures = MOD / "textures"
    textures.mkdir(exist_ok=True)
    print("Looking through the game's pictures...")
    tell("busy", text="Looking through the game's pictures")
    every, kept, wrong = look_through(dumps)
    jobs = [job for job in every if not args.only or job[1] in args.only]
    if args.again:
        (MOD / LEFT_ALONE).unlink(missing_ok=True)
    left = set((MOD / LEFT_ALONE).read_text(encoding="utf-8").split()) if (MOD / LEFT_ALONE).exists() else set()
    stamp = MOD / "version.txt"
    before = stamp.read_text(encoding="utf-8").strip() if stamp.exists() else ""
    names = MOD / MADE
    note_found(before, textures)
    if before not in ("2", str(VERSION)) and not names.exists():
        for was, now in wrong.items():
            was, now = textures / f"{was}.dds", textures / f"{now}.dds"
            if was != now and looks_like_ours(was) and not now.exists():
                was.rename(now)
    # Which of the pictures there are ours. Those from before there was a list are known by their names, and all by their look, as the player can have
    # put one of their own there. In doubt it isn't ours: hands off.
    ours = set(names.read_text(encoding="utf-8").split()) if names.exists() \
        else {f"{mark}.dds" for mark in kept.union(*(job[4] for job in every))}
    ours = {name for name in ours if looks_like_ours(textures / name)}
    names.write_text("".join(f"{name}\n" for name in sorted(ours)), encoding="utf-8")
    if before not in ("2", str(VERSION)):
        for name in {f"{mark}.dds" for mark in kept.union(*(job[4] for job in filter(outdated, every)))} & ours:
            (textures / name).unlink(missing_ok=True)
    note(f"{len(jobs)} pictures, made by version {before or 'none'}")
    todo = [job for job in jobs
            if not all(mark in left or (textures / f"{mark}.dds").exists() and not (args.again and f"{mark}.dds" in ours) for mark in job[4])]
    if before != str(VERSION):
        all_different([path for name in sorted(ours) if (path := textures / name).exists()])
    if not args.only:
        # From here on every single picture is right as it is, so the game can show those that there are.
        if todo:
            unfinished(len(todo), len(jobs))
        stamp.write_text(f"{VERSION}\n", encoding="utf-8")
    # The engine reads the list of mods from this file only. It adds what's new in the folder by itself.
    listing = MOD.parent / "mods.toml"
    if not listing.exists():
        listing.write_text('[[mods]]\nid = "hd-menus"\nenabled = true\n', encoding="utf-8")
    print(f"{len(jobs)} pictures, {len(todo)} still to make." + (" You can close this and go on later." if todo else ""), flush=True)
    need = sum(dots_of(job) * job[3] ** 2 * 4 * len(job[4]) for job in todo) + 500_000_000
    free = shutil.disk_usage(MOD).free
    note(f"graphics memory: {args.memory or 'not known'} MB")
    note(f"{len(todo)} to make, {len(jobs) - len(todo)} finished before, {free / 1e9:.1f} GB free, {need / 1e9:.1f} GB needed")
    if todo and free < need:
        no_room(need)
    begun = time.monotonic()
    meter = Meter(jobs, todo)
    meter.keep = None if args.only else unfinished
    tell("busy", meter.done, meter.total, "Trying how fast the graphics card is", part=int(1000 * meter.did / meter.whole))
    portraits = big_portraits() if any(job[1] in REDRAWN for job in todo) else {}
    taken = {size_of(path) for path in textures.glob("*.dds")}
    missed, whole = 0, sum(map(dots_of, todo))
    upscaler = Upscaler(program, args.gpu, args.memory, args.best, args.quick)
    note(f"way: {'best, as asked' if args.best else 'quick, as asked' if args.quick else 'by itself'}. First: {upscaler.words(upscaler.at)}")
    for batch in batches(todo):
        upscaler.left = 2 * whole  # colours, and how solid each dot is
        whole -= sum(map(dots_of, batch))
        missed += make(batch, upscaler, textures, taken, portraits, meter)
        print(f"  {meter.done} of {meter.total}  ({batch[0][0]}, {(time.monotonic() - begun) / 60:.0f} minutes so far)", flush=True)
        note(f"{meter.done} of {meter.total} finished, {batch[0][0]}")
    if missed * 2 > len(todo):
        stop("Most pictures came out wrong. Update the graphics driver and try again. If it stops here again, press Copy report and send it.")
    if not args.only:
        (MOD / UNFINISHED).unlink(missing_ok=True)
    print("\nStart the game to see them. For full sharpness: Esc, Display, Drawing size, 4K. Then start the game again.")
    note(f"DONE in {(time.monotonic() - begun) / 60:.0f} minutes" + (f"; {missed} left out" if missed else ""))
    tell("done", len(jobs), len(jobs))


def unfinished(left, total):
    """How many are still to make, and of how many: the menu and the report say so. Not having it doesn't stop anything."""
    try:
        fresh = MOD / (UNFINISHED + ".part")
        fresh.write_text(f"{left}\n{total}\n", encoding="utf-8")
        swap(fresh, MOD / UNFINISHED)
    except OSError as error:
        note(f"{UNFINISHED} can't be written: {error}")
        (MOD / UNFINISHED).touch()


def note_found(before, textures):
    """What was in the folders as this began: leftovers of an earlier version or of a run that was cut off tell why it goes as it does."""
    def read(name):
        try:
            return " ".join((MOD / name).read_text(encoding="utf-8", errors="replace").split()[:2]) or "empty"
        except OSError:
            return "none"
    pictures = sum(1 for path in textures.glob("*.dds"))
    tools = sorted(path.name for path in TOOLS.iterdir()) if TOOLS.exists() else []
    note(f"found: version {before or 'none'}, {pictures} pictures, {UNFINISHED} {read(UNFINISHED)}, "
         f"stopped.txt {'there' if (MOD / 'stopped.txt').exists() else 'none'}, {MADE} {'there' if (MOD / MADE).exists() else 'none'}; "
         f"tools: {', '.join(tools[:12]) or 'none'}{f' and {len(tools) - 12} more' if len(tools) > 12 else ''}")


def too_long_a_name(error, folder=None):
    """Windows takes 260 letters for a file with its folders, and says "path not found" (3) or "name too long" (206) for more. The Python
    packages go 110 letters deep."""
    code = getattr(error, "winerror", None)
    long = len(str(folder or TOOLS)) > 140
    return code == 206 or getattr(error, "errno", None) == errno.ENAMETOOLONG or code == 3 and long


def no_room(need=0):
    size = f"{need / 1e9:.0f} GB" if need else "about 5 GB"
    stop(f"There isn't enough room on the drive that the game is on. Make {size} free, then try again.")


def failed(error):
    """A mistake that nothing expected, said in words that tell the player what to do. Ends this when it knows such words."""
    note(traceback.format_exc())
    if getattr(error, "errno", None) == errno.ENOSPC or getattr(error, "winerror", None) == 112:
        no_room()
    if too_long_a_name(error):
        stop("The game's folder has too long a name for Windows: some files in it can't be made. Move the whole folder to a short place, "
             "such as C:\\Games\\SF3, then try again.")
    if isinstance(error, PermissionError):
        stop("Windows didn't let it write in the game's folder. If the folder is in Program Files or OneDrive, move it out of there. "
             "If Windows Security said that it blocked Python, allow it, then try again.")
    if isinstance(error, zipfile.BadZipFile):
        stop("One of the game's files in assets\\zip is damaged. Copy the folder assets from your unpacked game again.")
    if isinstance(error, MemoryError):
        stop("There isn't enough memory. Close other programs and try again: it goes on where it was.")
    tell("failed", text=clean(f"It stopped with a mistake: {error}. Press Copy report and send it.").replace("\n", " "))


if __name__ == "__main__":
    for stream in (sys.stdout, sys.stderr):  # a letter that the window can't show mustn't end it
        if stream:
            stream.reconfigure(errors="replace")
    try:
        main()
    except Exception as error:  # nobody sees the window when the game runs this
        failed(error)
        raise

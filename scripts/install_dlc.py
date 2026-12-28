#!/usr/bin/env python3
"""Installs 3rd Strike Online Edition DLC that you own into this project's data folder.

    python scripts/install_dlc.py [folder ...]

Looks through the folders (your Downloads folder if none are given) for DLC packages of this game. The originals are only
read. Running it again is safe.
"""
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import extract_dlc  # noqa: E402

ROOT = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), ".."))
TITLE_ID, TITLE = 0x58410B16, "58410B16"
CONTENT_TYPE, CONTENT = 2, "00000002"
SHARED = "0" * 16  # content every player on the PC can use
MUSIC = "4"  # VersionMajor in DLCPackInfo.inf: 1 Gill, 2 dip switches, 3 colours, 4 music, 5 matches


class NeedsUpdate(Exception):
    """The game without its title update has no code for this kind."""


def kind_of(folder):
    """The pack's VersionMajor, or "" when it has none."""
    try:
        with open(os.path.join(folder, "DLCPackInfo.inf"), encoding="utf-8", errors="replace") as f:
            for line in f:
                name, _, value = line.partition("=")
                if name.strip() == "VersionMajor":
                    return value.strip()
    except OSError:
        pass
    return ""


def remove(data_dir, file_name):
    shutil.rmtree(os.path.join(data_dir, SHARED, TITLE, CONTENT, file_name), ignore_errors=True)
    header = os.path.join(data_dir, SHARED, TITLE, "Headers", CONTENT, file_name + ".header")
    if os.path.exists(header):
        os.remove(header)


def package_name(path):
    """The DLC's title when `path` is a DLC package of this game, else None."""
    try:
        with open(path, "rb") as f:
            head = f.read(0x511)
    except OSError:
        return None
    if len(head) < 0x511 or head[:4] not in extract_dlc.STFS_MAGICS:
        return None
    if struct.unpack_from(">I", head, extract_dlc.OFF_TITLE_ID)[0] != TITLE_ID:
        return None
    if struct.unpack_from(">I", head, extract_dlc.OFF_CONTENT_TYPE)[0] != CONTENT_TYPE:
        return None
    name = head[extract_dlc.OFF_DISPLAY_NAME:0x511].decode("utf-16-be", "replace").split("\0")[0]
    return name.strip() or os.path.basename(path)


def install(path, data_dir):
    """Unpacks one package. A half-finished copy never replaces a good one."""
    file_name = os.path.basename(path)
    dest = os.path.join(data_dir, SHARED, TITLE, CONTENT, file_name)
    temp = dest + ".new"
    shutil.rmtree(temp, ignore_errors=True)
    os.makedirs(temp)
    try:
        package, count = extract_dlc.extract_package(path, temp)
        with open(path, "rb") as f:
            want = sum(e["length"] for e in extract_dlc.extract_tu.Stfs(f.read()).list_files() if not e["is_dir"])
        got = sum(os.path.getsize(os.path.join(w, n)) for w, _, names in os.walk(temp) for n in names)
        if not count or got != want:
            raise RuntimeError("the file is incomplete; download or copy it again")
        if kind_of(temp) == MUSIC:
            remove(data_dir, file_name)  # from an earlier version of this script
            raise NeedsUpdate
    except Exception:
        shutil.rmtree(temp, ignore_errors=True)
        raise
    shutil.rmtree(dest, ignore_errors=True)
    os.rename(temp, dest)
    extract_dlc.write_content_header(package, file_name, data_dir, SHARED, TITLE, CONTENT)
    return count


def main(folders, data_dir=os.path.join(ROOT, "data")):
    folders = folders or [os.path.join(os.path.expanduser("~"), "Downloads")]
    done, failed, music = set(), 0, set()
    for folder in folders:
        for where, _, files in os.walk(folder):
            for name in files:
                path = os.path.join(where, name)
                title = package_name(path) if name not in done | music else None
                if title is None:
                    continue
                try:
                    count = install(path, data_dir)
                    done.add(name)
                    print(f"  installed  {title} ({count} files)")
                except NeedsUpdate:
                    music.add(name)
                    print(f"  left out   {title}: the music packs need the title update, which this version is built without")
                except Exception as e:  # one bad package must not stop the rest
                    failed += 1
                    print(f"  FAILED     {title}: {e}")
    print(f"\n{len(done)} DLC installed" + (f", {failed} failed." if failed else "."))
    if done:
        print("Start the game to use them.")
    if not done and not failed:
        print("No DLC for this game was found in: " + ", ".join(folders))
    return 0 if done and not failed else 1


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))

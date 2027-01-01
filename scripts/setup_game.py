"""What Setup.bat does once the newest code is here: the game's own files, the build, and what to start.

The Setup kit (Setup.bat and setup.py, which players keep outside this folder) installs the tools and gets the code,
then runs finish() below. So a change to these steps reaches every player with the code, and the kit needn't be sent again.
The kit hands itself over as `kit`: say(text), run(args, cwd) -> exit code, and Stop, the exception for a problem
that the player has to read. Nothing here touches settings, saves, add-ons or HD pictures.
"""
import hashlib
import os
import shutil
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from game_name import GAME, OLD_GAME, file_name  # noqa: E402

XEX_SHA = "1eb116026b64737a63695977cc25f44104cbfed5d76f11777f34682c26cfab6e"


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for part in iter(lambda: f.read(1 << 20), b""):
            h.update(part)
    return h.hexdigest()


def find_assets(kit, places):
    """The unpacked game: a folder called assets holding the right default.xex."""
    wrong = None
    for place in places:
        for root, dirs, files in os.walk(place):
            if root[len(place):].count(os.sep) >= 7:
                dirs[:] = []
            if os.path.basename(root).lower() == "assets":
                dirs[:] = []
                xex = os.path.join(root, "default.xex")
                if os.path.isfile(xex):
                    if sha(xex) == XEX_SHA:
                        return root
                    wrong = root
    if wrong:
        raise kit.Stop("Found an unpacked game, but it's the wrong version: " + wrong)
    return None


def get_game(kit, target, places):
    dest = os.path.join(target, "assets")
    xex = os.path.join(dest, "default.xex")
    if os.path.isfile(xex) and sha(xex) == XEX_SHA and os.path.isfile(os.path.join(target, ".game-copied")):
        kit.say("  Already here.")
        return
    src = find_assets(kit, [place for place in places if os.path.abspath(place) != os.path.abspath(target)])
    if not src:
        raise kit.Stop("Could not find the unpacked game. Run Extract.bat next to the game file first, and leave its "
                       "assets folder where it is.")
    kit.say("  Copying from " + src)
    shutil.copytree(src, dest, dirs_exist_ok=True, ignore=shutil.ignore_patterns("*.xexp"))
    with open(os.path.join(target, ".git", "info", "exclude"), "a") as f:
        f.write("\n/.game-copied\n/Play.bat\n/setup-log.txt\n/Setup.bat\n/setup.py\n/SF3-Setup*/\n")
    open(os.path.join(target, ".game-copied"), "w").close()


def build(kit, target, windows):
    """Returns the name of the program to start."""
    if kit.run([sys.executable, "-m", "pip", "install", "--disable-pip-version-check", "cryptography"]):
        kit.say("  (That extra isn't needed for this step, so carrying on.)")
    os.environ["USF3_SETUP"] = "2"  # tells build.py that this kit knows the game's new name
    if kit.run([sys.executable, "-u", os.path.join("scripts", "build.py"), "--release"], cwd=target):
        raise kit.Stop("The build didn't finish, so the game is as it was before. If the lines above say that the game is "
                       "still open, close it and run Setup.bat again. Otherwise send Claude the log.")
    game = file_name(GAME, windows)
    if not os.path.isfile(os.path.join(target, game)):
        raise kit.Stop("The build finished but made no game. Send Claude the log.")
    # Play.bat stays: it also tells the game which Python made it, for the HD menu pictures.
    with open(os.path.join(target, "Play.bat"), "w", newline="\r\n") as f:
        f.write('@echo off\ncd /d "%~dp0"\n"' + sys.executable + '" scripts\\run.py\nif errorlevel 1 pause\n')
    return game


def finish(kit, target, places, windows=os.name == "nt"):
    kit.say("\n[3/4] Game files")
    get_game(kit, target, places)
    kit.say("\n[4/4] Building. This is the long part, and your PC will be busy.")
    game = build(kit, target, windows)
    kit.say("\nDONE. To play: open " + target + " and double-click " + game + ".")
    kit.say("Your settings, saves, colours, add-ons, songs, stages and HD pictures are as they were.")
    old = file_name(OLD_GAME, windows)
    if os.path.isfile(os.path.join(target, old)) and os.path.getsize(os.path.join(target, old)):
        kit.say("NOTE: " + old + " in that folder is the old version and was still open, so it could not be taken away. "
                "Close it and don't start it again. Run Setup.bat once more and it is gone.")

#!/usr/bin/env python3
"""The game's new file name: what build.py, run.py and the Setup steps do in the game's folder. Run: python tests/scripts/rename_test.py

Everything happens in temporary folders with small stand-in files. An old Setup kit can be tried too:
python tests/scripts/rename_test.py <folder with the old kit's setup.py>
"""
import importlib.util
import os
import shutil
import subprocess
import sys
import tempfile
import time

REPO = os.path.normpath(os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", ".."))
SCRIPTS = os.path.join(REPO, "scripts")
sys.path.insert(0, SCRIPTS)
import build  # noqa: E402
import game_name  # noqa: E402
import setup_game  # noqa: E402

FAILED = []


def check(what, ok):
    print(("ok    " if ok else "FAILED ") + what)
    if not ok:
        FAILED.append(what)


def write(path, text="x"):
    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w") as f:
        f.write(text)
    return path


def read(path):
    with open(path) as f:
        return f.read()


def folder():
    where = tempfile.mkdtemp(prefix="rename test é ")
    os.chdir(where)
    return where


def names():
    return sorted(name for name in os.listdir(".") if os.path.isfile(name))


def test_names_agree():
    cmake = read(os.path.join(REPO, "CMakeLists.txt"))
    check("CMake builds the file that the scripts look for", f'set(SF3TSOEREBORN_FILE_NAME "{game_name.GAME}")' in cmake
          and 'OUTPUT_NAME "${SF3TSOEREBORN_FILE_NAME}"' in cmake)
    check("the project and target keep their name", "project(sf3tsoereborn LANGUAGES CXX)" in cmake)
    check("the toolkit is still given the old name, so settings and logs stay",
          'new Sf3tsoerebornApp(ctx, "sf3tsoereborn",' in read(os.path.join(REPO, "src", "sf3tsoereborn_app.h")))
    for bat in ("Demo.bat", os.path.join("scripts", "testing", "Two-Players.bat")):
        text = read(os.path.join(REPO, bat))
        check(bat + " looks for the new name only", game_name.GAME + ".exe" in text and game_name.OLD_GAME + ".exe" not in text)
    rc = read(os.path.join(REPO, "src", "sf3tsoereborn.rc.in"))
    check("version block: the name, no company, fan project",
          rc.count('"Ultra Street Fighter 3 Third Strike Online"') == 2 and "CompanyName" not in rc.split("VERSIONINFO")[1]
          and "Fan project" in rc)


def test_put_in_place():
    folder()
    write("new/game", "game 2"), write("new/a.dll", "a 2"), write("new/b.dll", "b 1")
    write("game", "game 1"), write("a.dll", "a 1"), write("b.dll", "b 1")
    files = {"game": "new/game", "a.dll": "new/a.dll", "b.dll": "new/b.dll"}

    # the game is open, and one library really changed: nothing may be touched
    try:
        build.put_in_place(files, busy=lambda name: name in ("a.dll", "b.dll"))
        check("a changed library in use stops it", False)
    except build.InUse as error:
        check("a changed library in use stops it, and says which", str(error) == "a.dll")
    check("... and the folder is as before", (read("game"), read("a.dll"), names()) == ("game 1", "a 1", ["a.dll", "b.dll", "game"]))

    # copying breaks off half way (disk full): as before
    real_copy = shutil.copy2

    def copy(src, dst):
        if dst.startswith("a.dll"):
            raise OSError("disk full")
        return real_copy(src, dst)
    shutil.copy2 = copy
    try:
        build.put_in_place(files, busy=lambda name: False)
        check("a copy that fails stops it", False)
    except OSError:
        check("a copy that fails leaves the folder as before", (read("game"), read("a.dll"), names()) == ("game 1", "a 1", ["a.dll", "b.dll", "game"]))
    shutil.copy2 = real_copy

    # a rename breaks off after the game was already swapped: taken back
    real_replace = os.replace

    def replace(src, dst):
        if src == "a.dll.new":
            raise OSError("no")
        return real_replace(src, dst)
    os.replace = replace
    try:
        build.put_in_place(files, busy=lambda name: False)
        check("a rename that fails stops it", False)
    except OSError:
        check("a rename that fails is taken back: the old pair", (read("game"), read("a.dll"), names()) == ("game 1", "a 1", ["a.dll", "b.dll", "game"]))
    os.replace = real_replace

    # the same library in use doesn't matter
    changed = build.put_in_place(files, busy=lambda name: name == "b.dll")
    check("all new, unchanged library left alone though in use",
          (changed, read("game"), read("a.dll"), names()) == (["game", "a.dll"], "game 2", "a 2", ["a.dll", "b.dll", "game"]))

    # closed between the two renames of one file
    game, lib = game_name.file_name(game_name.GAME, build.platform.system() == "Windows"), "rexa" + build.lib_extension()
    write(game, "game 2"), write(lib, "a 2")
    os.replace(game, game + ".old"), write(game + ".new", "half"), write(lib + ".old", "a 1")
    own = {"sf3tsoereborn.toml.old": "my settings", "draft.new": "mine", "notes.old": "mine too", "dxgi" + build.lib_extension() + ".old": "switched off"}
    for name, text in own.items():
        write(name, text)
    build.recover_half_done()
    check("a build closed between two renames: whole again at the next one",
          (read(game), read(lib)) == ("game 2", "a 2") and not any(os.path.exists(name) for name in (game + ".old", game + ".new", lib + ".old")))
    check("... and a player's own .old and .new files are left alone", all(read(name) == text for name, text in own.items()))


def test_finish(windows):
    root = folder()
    new, old = game_name.file_name(game_name.GAME, windows), game_name.file_name(game_name.OLD_GAME, windows)
    ext = build.lib_extension()
    write(os.path.join("out", "b", new), "new game"), write(os.path.join("out", "b", old), "stale copy in the build folder")
    write(os.path.join("sdk", "rexruntime" + ext), "lib 2")
    write(old, "old game"), write("rexruntime" + ext, "lib 1"), write("rexruntimerd" + ext, "of another build")
    write("sf3tsoereborn.toml", "settings"), write(os.path.join("data", "save"), "save"), write("online-id", "me")
    libs = {"rexruntime" + ext: os.path.join("sdk", "rexruntime" + ext)}
    code = build.finish(os.path.join("out", "b", new), new, libs, windows)
    check(f"[{'Windows' if windows else 'other'} names] new game in, old one out, settings and saves untouched",
          code == 0 and names() == sorted([new, "rexruntime" + ext, "sf3tsoereborn.toml", "online-id"]) and read(new) == "new game"
          and read("rexruntime" + ext) == "lib 2" and read("sf3tsoereborn.toml") == "settings" and read(os.path.join("data", "save")) == "save")
    check("... and no old copy left in the build folder", not os.path.exists(os.path.join("out", "b", old)))

    # the old game is open: it stays, with a clear line, and goes at the next start through run.py
    write(old, "old game"), write(os.path.join("out", "b", new), "newer game")
    real_remove = os.remove

    def remove(path):
        if os.path.basename(path) == old:
            raise PermissionError("in use")
        return real_remove(path)
    os.remove = remove
    code = build.finish(os.path.join("out", "b", new), new, libs, windows)
    os.remove = real_remove
    check("old game open: new one in place, old one left for next time", code == 0 and read(new) == "newer game" and read(old) == "old game")
    check("... next time", game_name.tidy_old_game(root, windows) and not os.path.exists(old))

    # the new game itself is open and changed: exit code 1, nothing touched
    write(os.path.join("out", "b", new), "newest game")
    real_in_use = build.in_use
    build.in_use = lambda name: name == new
    code = build.finish(os.path.join("out", "b", new), new, libs, windows)
    build.in_use = real_in_use
    check("new game open while building: stops with 1, nothing changed", code == 1 and read(new) == "newer game")

    # never without a new game
    os.remove(new), write(old, "old game")
    check("the old game is never taken away while there is no new one", not game_name.tidy_old_game(root, windows) and read(old) == "old game")


def test_run_py():
    root = folder()
    shutil.copytree(SCRIPTS, "scripts", ignore=shutil.ignore_patterns("__pycache__"))
    windows = os.name == "nt"
    new, old = game_name.file_name(game_name.GAME, windows), game_name.file_name(game_name.OLD_GAME, windows)

    def program(name, code):
        write(name, f"#!/bin/sh\necho \"$0|$*\" > started.txt\nexit {code}\n")
        os.chmod(name, 0o755)

    def run(*more):
        if os.path.exists("started.txt"):
            os.remove("started.txt")
        done = subprocess.run([sys.executable, os.path.join("scripts", "run.py"), *more], capture_output=True, text=True)
        return done.returncode, read("started.txt").strip() if os.path.exists("started.txt") else done.stderr.strip()

    if windows:
        print("skipped: run.py with stand-in programs (needs a shell)")
        return
    code, said = run()
    check("run.py, nothing built: says so", code == 1 and "Setup.bat" in said)
    write(old, "")
    code, said = run()
    check("run.py, only the empty stand-in: not started", code == 1 and "Setup.bat" in said)
    program(old, 5)
    code, said = run("--a b", "ü")
    check("run.py, update not built yet: the old working game, its arguments and exit code", code == 5 and said.startswith(os.path.join(root, old) + "|")
          and said.endswith("--a b ü"))
    program(new, 7)
    code, said = run("x")
    check("run.py, both there: the new one, and the old one is gone", code == 7 and said.startswith(os.path.join(root, new) + "|") and not os.path.exists(old))


class Kit:
    """What setup.py hands to scripts/setup_game.py."""
    class Stop(Exception):
        pass

    def __init__(self, build_does):
        self.said, self.ran, self.build_does = [], [], build_does

    def say(self, text=""):
        self.said.append(text)

    def run(self, args, cwd=None):
        self.ran.append(args)
        return self.build_does(cwd) if args[-1] == "--release" else 0


def test_setup_steps():
    root = folder()
    target = os.path.join(root, "SF3-Online")
    write(os.path.join(target, ".git", "info", "exclude"), "")
    for name, text in (("assets/default.xex", "the game"), ("assets/dlc/pack", "dlc"), ("data/settings.toml", "s"), ("mods/hd-menus/p.dds", "hd"),
                       ("sf3tsoereborn.toml", "keys"), ("online-id", "id"), (".game-copied", "")):
        write(os.path.join(target, name), text)
    setup_game.XEX_SHA = setup_game.sha(os.path.join(target, "assets", "default.xex"))
    before = {name: read(os.path.join(target, name)) for name in ("assets/default.xex", "assets/dlc/pack", "data/settings.toml", "mods/hd-menus/p.dds",
                                                                   "sf3tsoereborn.toml", "online-id")}

    def good(cwd):
        write(os.path.join(cwd, "USF3-Online.exe"), "game")
        return 0
    kit = Kit(good)
    setup_game.finish(kit, target, [target, root], windows=True)
    check("Setup on a PC that has the game: done, says what to start", any("double-click USF3-Online.exe" in line for line in kit.said)
          and os.environ.get("USF3_SETUP") == "2" and "scripts\\run.py" in read(os.path.join(target, "Play.bat")))
    check("... and nothing of the player's changed", before == {name: read(os.path.join(target, name)) for name in before})

    kit = Kit(lambda cwd: 1)
    try:
        setup_game.finish(kit, target, [root], windows=True)
        check("Setup, build fails: stops", False)
    except Kit.Stop as error:
        check("Setup, build fails: stops and says that the game is as before", "as it was before" in str(error))

    os.remove(os.path.join(target, "USF3-Online.exe"))
    kit = Kit(lambda cwd: 0)
    try:
        setup_game.finish(kit, target, [root], windows=True)
        check("Setup, build made nothing: stops", False)
    except Kit.Stop as error:
        check("Setup, build made nothing: stops", "made no game" in str(error))

    write(os.path.join(target, "sf3tsoereborn.exe"), "old and open")
    kit = Kit(good)
    setup_game.finish(kit, target, [root], windows=True)
    check("Setup, old game was open: says so", any(line.startswith("NOTE: sf3tsoereborn.exe") for line in kit.said))

    # a PC without the game in the folder yet: found in Downloads, copied without the update file
    fresh = os.path.join(root, "fresh")
    write(os.path.join(fresh, ".git", "info", "exclude"), "")
    downloads = os.path.join(root, "Downloads", "Game (XBLA)", "58410B16", "assets")
    write(os.path.join(downloads, "default.xex"), "the game"), write(os.path.join(downloads, "default.xexp"), "u"), write(os.path.join(downloads, "zip", "a.zip"), "z")
    kit = Kit(good)
    setup_game.finish(kit, fresh, [os.path.join(root, "Downloads")], windows=True)
    check("Setup on a fresh PC: the game's files copied, built", sorted(os.listdir(os.path.join(fresh, "assets"))) == ["default.xex", "zip"]
          and os.path.isfile(os.path.join(fresh, ".game-copied")) and os.path.isfile(os.path.join(fresh, "USF3-Online.exe")))
    kit = Kit(good)
    try:
        setup_game.finish(kit, os.path.join(root, "none"), [os.path.join(root, "none")], windows=True)
        check("Setup without the game's files: stops", False)
    except Kit.Stop as error:
        check("Setup without the game's files: stops", "Extract.bat" in str(error))
    os.environ.pop("USF3_SETUP", None)


OLD_KIT_DRIVER = r"""
import os, sys
sys.path.insert(0, sys.argv[1])
import setup as kit
real = kit.run
kit.run = lambda args, cwd=None: 0 if "pip" in args else real(args, cwd)
try:
    kit.build(sys.argv[2])
    print("KIT: build step ended well")
except kit.Stop as error:
    print("KIT STOPPED:", error)
"""

STAND_IN_BUILD = r"""
import os, sys
sys.path.insert(0, sys.argv[1])
import build
os.chdir(os.path.dirname(os.path.dirname(os.path.abspath(__file__))))
sys.exit(build.finish(os.path.join("out", "b", "USF3-Online.exe"), "USF3-Online.exe", {}, True, old_setup_wait=2))
"""


def test_old_kit(kit_folder):
    """The real old kit's build step, as its own program, with a build.py that only does our last step (with Windows' names)."""
    root = folder()
    target = os.path.join(root, "SF3-Online")
    write(os.path.join(target, "scripts", "build.py"), STAND_IN_BUILD.replace("sys.argv[1]", repr(SCRIPTS)))
    write(os.path.join(target, "out", "b", "USF3-Online.exe"), "new game")
    write(os.path.join(target, "sf3tsoereborn.exe"), "old game"), write(os.path.join(target, ".game-copied"), "")
    env = {name: value for name, value in os.environ.items() if name != "USF3_SETUP"}
    start = time.time()
    done = subprocess.run([sys.executable, "-c", OLD_KIT_DRIVER, kit_folder, target], capture_output=True, text=True, env=env, timeout=60)
    took = time.time() - start
    print("      | " + done.stdout.strip().replace("\n", "\n      | "))
    check("old kit: its check after the build passes", "KIT: build step ended well" in done.stdout and "STOPPED" not in done.stdout)
    check("old kit: it didn't have to wait for our helper", took < 1.9)
    old = os.path.join(target, "sf3tsoereborn.exe")
    check("old kit: the new game is there, and what it found under the old name is empty, not a game",
          read(os.path.join(target, "USF3-Online.exe")) == "new game" and os.path.isfile(old) and os.path.getsize(old) == 0)
    for _ in range(100):
        if not os.path.exists(old):
            break
        time.sleep(0.1)
    check("old kit: the empty file goes away by itself after the kit has ended", not os.path.exists(old))


if __name__ == "__main__":
    here = os.getcwd()
    test_names_agree()
    test_put_in_place()
    test_finish(True)
    test_finish(False)
    test_run_py()
    test_setup_steps()
    for kit_folder in sys.argv[1:]:
        test_old_kit(os.path.abspath(os.path.join(here, kit_folder)))
    print("\n%d failed" % len(FAILED))
    sys.exit(1 if FAILED else 0)

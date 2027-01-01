#!/usr/bin/env python3
import atexit
import filecmp
import hashlib
import os
import sys
import glob
import platform
import shutil
import subprocess
import tomllib

from game_name import GAME, OLD_GAME, file_name, tidy_old_game


def detect_preset(build_type="release"):
    os_name = platform.system()
    arch = platform.machine().lower()

    if os_name == "Linux":
        os_id = "linux"
    elif os_name == "Windows":
        os_id = "win"
    elif os_name == "Darwin":
        os_id = "mac"
    else:
        raise RuntimeError(f"Unsupported OS: {os_name}")

    if arch in ("x86_64", "amd64"):
        arch_id = "amd64"
    elif arch in ("aarch64", "arm64"):
        arch_id = "arm64"
    else:
        raise RuntimeError(f"Unsupported architecture: {arch}")

    return f"{os_id}-{arch_id}-{build_type}"


def check_deps():
    missing = [dep for dep in ("cmake", "ninja") if shutil.which(dep) is None]
    if missing:
        print(f"error: missing required tool(s): {', '.join(missing)}", file=sys.stderr)
        sys.exit(1)


def find_clangxx():
    # Versioned binaries (clang++-20, clang++-22, …) only exist on Linux.
    if platform.system() != "Windows":
        for version in range(30, 17, -1):
            if shutil.which(f"clang++-{version}"):
                return f"clang++-{version}"
    if shutil.which("clang++"):
        return "clang++"
    print("error: no clang++ compiler found in PATH", file=sys.stderr)
    sys.exit(1)


def run(args, check=True, **kwargs):
    print(f"+ {' '.join(str(a) for a in args)}")
    result = subprocess.run(args, **kwargs)
    if result.returncode != 0 and check:
        sys.exit(result.returncode)
    return result


def load_manifest(path):
    with open(path, "rb") as f:
        return tomllib.load(f)


def blank_manifest_sdk_version(manifest_path):
    with open(manifest_path, "r") as f:
        lines = f.readlines()
    # In a file of its own first: closing the window at this moment mustn't leave the manifest empty.
    with open(manifest_path + ".new", "w") as f:
        for line in lines:
            if line.startswith("sdk_version"):
                f.write('sdk_version = ""\n')
            else:
                f.write(line)
    os.replace(manifest_path + ".new", manifest_path)


def repair_manifest(manifest_path):
    """A build that was closed while it wrote the manifest leaves it empty or cut off, and then no build works. Git has it whole."""
    try:
        manifest = load_manifest(manifest_path)
        if "name" in manifest["project"] and "file_path" in manifest["entrypoint"]:
            return
    except (KeyError, TypeError, ValueError):
        pass
    print(f"+ {manifest_path} was left unfinished by a build that was closed; putting it back")
    if run(["git", "checkout", "HEAD", "--", manifest_path], check=False).returncode != 0:
        print(f"error: couldn't put {manifest_path} back", file=sys.stderr)
        sys.exit(1)
    # The generated code may be cut off as well, so it's made again.
    stamp = os.path.join("out", "codegen.stamp")
    if os.path.exists(stamp):
        os.remove(stamp)


def compute_codegen_hash(manifest, manifest_path):
    """Hash every input that determines codegen output."""
    h = hashlib.sha256()

    # 1. XEX binary
    xex_path = manifest["entrypoint"]["file_path"]
    with open(xex_path, "rb") as f:
        while chunk := f.read(1 << 20):
            h.update(chunk)

    # 1b. Title-update delta patch, if staged. Codegen analyses base+patch, so the
    #     patch is a codegen input; including it makes the stamp flip between
    #     vanilla and --tu builds and re-runs codegen when the TU changes.
    xexp_path = xex_path + "p"
    if os.path.exists(xexp_path):
        with open(xexp_path, "rb") as f:
            while chunk := f.read(1 << 20):
                h.update(chunk)

    # 2. Include files (e.g. sf3tsoereborn_config.toml)
    for inc in manifest["entrypoint"].get("includes", []):
        with open(inc, "rb") as f:
            h.update(f.read())

    # 3. Manifest itself, with sdk_version normalized out (codegen re-stamps it,
    #    build.py blanks it again — either way the hash must be stable).
    with open(manifest_path, "r") as f:
        for line in f:
            if not line.startswith("sdk_version"):
                h.update(line.encode())

    # 4. SDK identity
    sdk_version_file = os.path.join(os.path.dirname(manifest_path), ".sdk-version")
    if os.path.exists(sdk_version_file):
        with open(sdk_version_file, "rb") as f:
            h.update(f.read())

    return h.hexdigest()


# macOS has no Vulkan of its own, so the SDK's CMake stages a loader, MoltenVK
# and the driver manifest into <build dir>/vulkan (rexglue_helpers.cmake). The
# manifest is the only way the loader finds a driver: without it vkCreateInstance
# returns VK_ERROR_INCOMPATIBLE_DRIVER even with libMoltenVK.dylib right there.
VULKAN_RUNTIME_DIR = "vulkan"


def lib_extension():
    if platform.system() == "Windows":
        return ".dll"
    if platform.system() == "Darwin":
        return ".dylib"
    return ".so"


def runtime_libs(is_windows, sdk_dir, build_type):
    """The toolkit's libraries that belong beside the game: {file name: where it is in the SDK}."""
    # The SDK ships all build variants of each shared lib side by side
    # (e.g. rexruntime.dll, rexruntimed.dll, rexruntimerd.dll for release,
    # debug, and relwithdebinfo respectively) — only take the one matching
    # the variant we just built, identified by its filename suffix.
    variant_suffix = {"release": "", "debug": "d", "relwithdebinfo": "rd"}[build_type]

    src_dir = os.path.join(sdk_dir, "bin" if is_windows else "lib")
    ext = lib_extension()

    found = {}
    if not os.path.isdir(src_dir):
        return found
    for name in sorted(os.listdir(src_dir)):
        if not name.endswith(ext):
            continue
        stem = name[: -len(ext)]
        stem_suffix = "rd" if stem.endswith("rd") else "d" if stem.endswith("d") else ""
        if stem_suffix != variant_suffix:
            continue
        found[name] = os.path.join(src_dir, name)
    return found


class InUse(Exception):
    """Files of the game that Windows won't let us replace: the game is running."""


def in_use(path):
    """Windows doesn't let a running program or its libraries be written to. Other systems don't mind."""
    if platform.system() != "Windows" or not os.path.isfile(path):
        return False
    try:
        with open(path, "r+b"):
            return False
    except OSError:
        return True


def _remove_quietly(path):
    try:
        os.remove(path)
    except OSError:
        pass


def recover_half_done():
    """Cleans up after a build that was closed while it put the new files in place: the folder has a whole game again.

    put_in_place moves each old file to <name>.old before the new one takes its place, so a missing file still has its .old.
    Only the game and the toolkit's libraries: a player may keep files of their own here, such as sf3tsoereborn.toml.old or dxgi.dll.old.
    """
    windows = platform.system() == "Windows"

    def ours(path):
        name = path[: -len(".old")]  # as long as ".new"
        return name in (file_name(GAME, windows), file_name(OLD_GAME, windows)) or (
            name.startswith(("rex", "librex")) and name.endswith(lib_extension()))

    for old in filter(ours, glob.glob("*.old")):
        name = old[: -len(".old")]
        if os.path.exists(name):
            _remove_quietly(old)
        else:
            print(f"+ mv {old} {name} (an earlier build was closed half way)")
            os.replace(old, name)
    for new in filter(ours, glob.glob("*.new")):
        _remove_quietly(new)


def put_in_place(files, busy=None):
    """Puts the new game and its libraries into the game's folder: all of them, or none, so that what is there always belongs together.

    files is {name in the folder: the new file}. Files that are the same already are left alone, so a game that is still
    open only stops this when something it uses really has to change. Returns the names that were replaced.
    """
    changed = {name: src for name, src in files.items() if not (os.path.isfile(name) and filecmp.cmp(src, name, shallow=False))}
    locked = [name for name in changed if (busy or in_use)(name)]
    if locked:
        raise InUse(", ".join(locked))
    try:
        for name, src in changed.items():
            print(f"+ cp {src} {name}")
            shutil.copy2(src, name + ".new")
    except OSError:
        for name in changed:
            _remove_quietly(name + ".new")
        raise

    # Everything new is here whole. Now only renames, each of which can be taken back.
    done = []
    try:
        for name in changed:
            had = os.path.isfile(name)
            if had:
                os.replace(name, name + ".old")
            done.append((name, had))
            os.replace(name + ".new", name)
    except OSError:
        for name, had in reversed(done):
            if had:
                if os.path.isfile(name + ".old"):
                    os.replace(name + ".old", name)
            elif os.path.isfile(name):
                os.remove(name)
        for name in changed:
            _remove_quietly(name + ".new")
        raise
    for name, had in done:
        if had:
            _remove_quietly(name + ".old")
    return list(changed)


# Setup kits from before the new name look for sf3tsoereborn.exe right after this script ends and otherwise say that the
# build made no game. So for those an empty file with that name is left, and this takes it away again half a minute
# after whatever started us has ended. An empty file can't be started: Windows says that it isn't a program.
_REMOVE_LATER = r"""
import os, sys, time
number, path = int(sys.argv[1]), sys.argv[2]
if os.name == "nt":
    import ctypes
    kernel = ctypes.WinDLL("kernel32")
    kernel.OpenProcess.restype = ctypes.c_void_p
    kernel.OpenProcess.argtypes = [ctypes.c_uint32, ctypes.c_int, ctypes.c_uint32]
    kernel.WaitForSingleObject.argtypes = [ctypes.c_void_p, ctypes.c_uint32]
    handle = kernel.OpenProcess(0x00100000, 0, number)  # SYNCHRONIZE: only to wait for its end
    if handle:
        kernel.WaitForSingleObject(handle, 30 * 60 * 1000)
else:
    for _ in range(30 * 60 * 10):
        try:
            os.kill(number, 0)
        except OSError:
            break
        time.sleep(0.1)
time.sleep(float(sys.argv[3]))
try:
    if os.path.getsize(path) == 0:
        os.remove(path)
except OSError:
    pass
"""


def from_old_setup(root):
    """True when an old Setup kit runs us: it made this folder (.game-copied) and doesn't say that it knows the new name."""
    return os.path.isfile(os.path.join(root, ".game-copied")) and not os.environ.get("USF3_SETUP")


def stand_in_for_old_setup(root, windows, wait=30):
    """See _REMOVE_LATER. Returns the helper, or None when nothing was needed or possible."""
    old = os.path.join(root, file_name(OLD_GAME, windows))
    if os.path.exists(old):  # the real old one is still there (in use): that kit is content with it
        return None
    try:
        open(old, "w").close()
        more = {"creationflags": 0x08000000 | 0x00000200} if os.name == "nt" else {"start_new_session": True}  # no window, own group
        # It must not hold on to our output: the kit reads that to its end before it goes on.
        return subprocess.Popen([sys.executable, "-c", _REMOVE_LATER, str(os.getppid()), os.path.abspath(old), str(wait)],
                                stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, close_fds=True, **more)
    except OSError as error:
        print(f"+ no stand-in for the old Setup: {error}")
        _remove_quietly(old)
        return None


def finish(build_output, exe_name, libs, is_windows, root=".", old_setup_wait=30):
    """After a build that went well: the new game into its folder, the old-named one out of it. Returns the exit code."""
    files = {exe_name: build_output, **libs}
    try:
        put_in_place(files)
    except InUse as error:
        print(f"\nThe new game is built, but it can't be put in place: {error} can't be replaced.\n"
              f"The game is probably still open. Close it, then run Setup.bat again: that is quick now.", file=sys.stderr)
        return 1

    # Libraries of another kind of build (debug beside release) would only confuse
    lib_suffix = lib_extension()
    for name in os.listdir("."):
        if name.endswith(lib_suffix) and name not in files and os.path.isfile(name):
            print(f"+ rm {name}")
            _remove_quietly(name)

    old_name = file_name(OLD_GAME, is_windows)
    had_old = os.path.isfile(old_name)
    gone = tidy_old_game(root, is_windows)
    # The build folder keeps a copy from before the new name, which nothing would ever build again
    _remove_quietly(os.path.join(os.path.dirname(build_output), old_name))
    if had_old:
        print(f"\nThe game's program is now called {exe_name}. Your settings, saves, colours and online name are untouched.")
        if gone:
            print(f"+ rm {old_name} (the program under its old name, so that no old version gets started by mistake)")
        else:
            print(f"{old_name} is the old version and is still open, so it stays for now. Close it; it goes away the next time "
                  f"you play through Play.bat or run Setup.bat. Until then start {exe_name}, not that one.")
    if is_windows and from_old_setup(root) and stand_in_for_old_setup(root, is_windows, old_setup_wait):
        print(f"(This Setup.bat is from before the new name. It works, but ask for the new one. An empty {old_name} is here "
              f"for it to find and goes away by itself in a minute. Start the game with Play.bat or {exe_name}.)")
    return 0


def do_package(name, project_name, is_windows):
    import zipfile
    import tarfile

    pkg_dir = "pkg"
    os.makedirs(pkg_dir, exist_ok=True)

    exe = file_name(GAME, is_windows)
    lib_suffix = lib_extension()
    candidates = [exe] + sorted(f for f in os.listdir(".") if f.endswith(lib_suffix))
    for src in candidates:
        if os.path.isfile(src):
            print(f"+ cp {src} {pkg_dir}/")
            shutil.copy2(src, pkg_dir)

    # The only directory in the payload, and only on macOS. Shipping the dylibs
    # without it is what left a mac build unable to create a Vulkan instance.
    if os.path.isdir(VULKAN_RUNTIME_DIR):
        print(f"+ cp -r {VULKAN_RUNTIME_DIR} {pkg_dir}/")
        shutil.copytree(VULKAN_RUNTIME_DIR, os.path.join(pkg_dir, VULKAN_RUNTIME_DIR),
                        dirs_exist_ok=True)

    # Static options mirror scripts/run.py's fixed CLI flags. game_data_root is
    # deliberately not set here: the config file overrides CLI args (see the
    # CVar precedence rules), which would defeat the launcher script's detection
    # of the assets/update/mods directories below.
    config_path = os.path.join(pkg_dir, f"{project_name}.toml")
    print(f"+ write {config_path}")
    with open(config_path, "w") as f:
        f.write('# Preferences\n')
        f.write('game_data_root = "./assets"\n')
        f.write('user_data_root = "./data"\n')
        f.write('update_data_root = "./update"\n')
        f.write('mnk_capture_mouse = false\n')
        f.write('mnk_mode = true\n\n')
        f.write('# User Info\n')
        f.write('user_name = "User"\n')
        f.write('user_language = 1\n')
        f.write('license_mask = 1\n\n')
        f.write('# Graphics settings\n')
        f.write('gpu_plugin = "xenos"\n')
        f.write('gpu_backend = "vulkan" # either "d3d12", "vulkan" or "any"\n')
        f.write('vsync_follows_gpu = true\n')
        f.write('gpu_allow_invalid_fetch_constants = true\n')
        f.write('clear_memory_page_state = false\n')
        f.write('occlusion_query_enable = false\n')
        f.write('readback_memexport = false\n')
        f.write('execute_unclipped_draw_vs_on_cpu = true\n')
        f.write('execute_unclipped_draw_vs_on_cpu_with_scissor = true\n')
        f.write('fullscreen = true\n')
        f.write('resolution = "720p" # either "720p" or "1080p"\n')
        f.write('vulkan_device = -1\n\n')
        f.write('# Keyboard controls\n')
        f.write(f'keybind_a = "J"{"\t"*5}# Low Kick\n')
        f.write(f'keybind_b = "K"{"\t"*5}# Mid Kick\n')
        f.write(f'keybind_x = "U"{"\t"*5}# Low Punch\n')
        f.write(f'keybind_y = "I"{"\t"*5}# Mid Punch\n')
        f.write(f'keybind_left_trigger = "Y"{"\t"*3}# L+M+H Kick\n')
        f.write(f'keybind_right_trigger = "L"{"\t"*3}# Heavy Kick\n')
        f.write(f'keybind_left_shoulder = "H"{"\t"*3}# L+M+H Punch\n')
        f.write(f'keybind_right_shoulder = "O"{"\t"*3}# Heavy Punch\n')
        f.write(f'keybind_back = "Escape"{"\t"*3}# Select\n')
        f.write(f'keybind_start = "Return"{"\t"*3}# Start\n')
        f.write('keybind_dpad_up = "Up"\n')
        f.write('keybind_dpad_left = "Left"\n')
        f.write('keybind_dpad_down = "Down"\n')
        f.write('keybind_dpad_right = "Right"\n')
        
    script_dir = os.path.dirname(os.path.abspath(__file__))
    pkg_scripts_dir = os.path.join(pkg_dir, "scripts")
    os.makedirs(pkg_scripts_dir, exist_ok=True)
    for script_name in ("extract_tu.py", "extract_game_xbla.py"):
        src = os.path.join(script_dir, script_name)
        print(f"+ cp {src} {pkg_scripts_dir}/")
        shutil.copy2(src, pkg_scripts_dir)

    root_dir = os.path.normpath(os.path.join(script_dir, ".."))
    readme_src = os.path.join(root_dir, "README.md")
    print(f"+ cp {readme_src} {pkg_dir}/")
    shutil.copy2(readme_src, pkg_dir)

    os.makedirs(os.path.join(pkg_dir, "assets"), exist_ok=True)
    os.makedirs(os.path.join(pkg_dir, "update"), exist_ok=True)

    if is_windows:
        archive_path = f"{name}.zip"
        print(f"+ zip {archive_path}")
        with zipfile.ZipFile(archive_path, "w", zipfile.ZIP_DEFLATED) as zf:
            for dirpath, dirnames, filenames in os.walk(pkg_dir):
                if not filenames and not dirnames:
                    arcname = os.path.relpath(dirpath, pkg_dir) + "/"
                    zf.writestr(arcname, "")
                for f in sorted(filenames):
                    src = os.path.join(dirpath, f)
                    arcname = os.path.relpath(src, pkg_dir)
                    zf.write(src, arcname)
    else:
        archive_path = f"{name}.tar.gz"
        print(f"+ tar {archive_path}")
        with tarfile.open(archive_path, "w:gz") as tf:
            for f in sorted(os.listdir(pkg_dir)):
                tf.add(os.path.join(pkg_dir, f), arcname=f)

    github_env = os.environ.get("GITHUB_ENV")
    if github_env:
        with open(github_env, "a") as fh:
            fh.write(f"ARTIFACT_PATH={archive_path}\n")
            fh.write(f"ARTIFACT_NAME={name}\n")


def parse_args():
    import argparse
    p = argparse.ArgumentParser()
    p.add_argument("--sdk-dir", default="sdk", help="Path to the ReXGlue SDK (default: sdk)")
    p.add_argument("--package", metavar="NAME", help="Package built output into NAME.zip (Windows) or NAME.tar.gz (Linux); skips the build")
    p.add_argument("--release", action="store_true", help="Build an optimized release without debug symbols (uses the release CMake preset); default is RelWithDebInfo")
    p.add_argument("--force-codegen", action="store_true", help="Force codegen even if inputs are unchanged")
    p.add_argument("--strict-codegen", action="store_true", help="Abort the build if codegen returns a non-zero exit code")
    p.add_argument(
        "--tu",
        nargs="+",
        metavar="PACKAGE",
        help="Build with a title update. Pass the TU package(s) (LIVE/CON/PIRS) or a "
        "directory containing them; the variant matching your base XEX is selected by "
        "digest, staged as a sibling assets/default.xexp, and baked in by codegen.",
    )
    return p.parse_args()


def stage_title_update(tu_args, xex_path):
    """Select the TU variant matching xex_path and stage it as the sibling '<xex>p'.

    Also extracts the TU's data files (the replacement audio track) into update/,
    which run.py mounts as the update: device. Returns the target version label.
    Exits on no match.
    """
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import extract_tu

    packages = []
    for arg in tu_args:
        if os.path.isdir(arg):
            packages += sorted(glob.glob(os.path.join(arg, "tu*")))
        else:
            packages.append(arg)
    if not packages:
        print(f"error: no TU packages found in {tu_args}", file=sys.stderr)
        sys.exit(1)

    pkg, xexp, version = extract_tu.select_matching(packages, xex_path)
    if not pkg:
        print(
            f"error: none of the given TU packages match the base XEX "
            f"({extract_tu.base_signature(xex_path)}). They are for other game revisions.",
            file=sys.stderr,
        )
        sys.exit(1)

    staged = xex_path + "p"  # the loader (codegen + runtime) applies the sibling '<name>p'
    with open(staged, "wb") as f:
        f.write(xexp)
    print(f"+ title update: {os.path.basename(pkg)} -> v{version}, staged {staged}")
    n = extract_tu.extract_update_tree(pkg, "update")
    print(f"+ title update: extracted {n} data file(s) -> update/ (mounted as update:)")
    return version


def derive_tu_manifest(manifest_path, base_config, tu_config):
    """Point the project manifest at the standalone TU config, in place.

    The vanilla manifest/config target the unpatched image; the TU config is a
    standalone set of hints for the patched image. It has to be the real
    *_manifest.toml, not a side file: generated/rexglue.cmake's codegen custom
    command always runs against that filename.

    Returns the ORIGINAL manifest text so the caller can put it back -- without
    that, the swap outlives the build: the working tree stays dirty and a later
    vanilla build reads the TU config as its base config.
    """
    with open(manifest_path) as f:
        original_text = f.read()
    with open(manifest_path, "w") as f:
        f.write(original_text.replace(f'"{base_config}"', f'"{tu_config}"'))
    return original_text


def main():
    args = parse_args()

    script_dir = os.path.dirname(os.path.abspath(__file__))
    root = os.path.normpath(os.path.join(script_dir, ".."))
    os.chdir(root)

    is_windows = platform.system() == "Windows"

    manifests = glob.glob("*_manifest.toml")
    if len(manifests) != 1:
        print(
            f"error: expected exactly one *_manifest.toml in the repo root, "
            f"found: {manifests if manifests else 'none'}",
            file=sys.stderr,
        )
        sys.exit(1)
    manifest_path = manifests[0]
    repair_manifest(manifest_path)
    manifest = load_manifest(manifest_path)
    project_name = manifest["project"]["name"]
    recover_half_done()

    if args.package:
        do_package(args.package, project_name, is_windows)
        return

    sdk_dir = args.sdk_dir
    rexglue = os.path.join(sdk_dir, "bin", "rexglue.exe" if is_windows else "rexglue")

    if not os.path.exists(rexglue):
        print(f"SDK not found at '{sdk_dir}' — downloading pinned version...")
        run([sys.executable, os.path.join(script_dir, "download-sdk.py"), os.path.abspath(sdk_dir), "--pinned"])

    xex_path = manifest["entrypoint"]["file_path"]

    if not os.path.exists(xex_path):
        print(f"error: XEX not found at '{xex_path}' — place the game's default.xex there before building", file=sys.stderr)
        sys.exit(1)

    # Title update: stage the matching delta patch as a sibling assets/default.xexp
    # (codegen + runtime both apply it automatically) and switch codegen to the
    # standalone TU config. A non-TU build clears any stale patch so it reverts to
    # the vanilla image.
    base_config = manifest["entrypoint"]["includes"][0]
    tu_version = None
    sibling_patch = xex_path + "p"
    if args.tu:
        tu_version = stage_title_update(args.tu, xex_path)
        tu_config = "sf3tsoereborn_tu_config.toml"
        if not os.path.exists(tu_config):
            print(f"error: {tu_config} not found (needed for --tu codegen)", file=sys.stderr)
            sys.exit(1)
        original_manifest = derive_tu_manifest(manifest_path, base_config, tu_config)

        # Undo the swap however the script ends (success, failed build, an early
        # sys.exit, Ctrl-C), then blank the sdk_version codegen re-stamped.
        def _restore_manifest(path=manifest_path, text=original_manifest):
            with open(path, "w") as f:
                f.write(text)
            blank_manifest_sdk_version(path)
            print(f"+ restored {path} (TU config swap was temporary)")

        atexit.register(_restore_manifest)
    elif os.path.exists(sibling_patch):
        print(f"+ rm {sibling_patch} (not a TU build)")
        os.remove(sibling_patch)

    check_deps()

    build_type = "release" if args.release else "relwithdebinfo"
    preset = detect_preset(build_type)
    # Not the project's name: see game_name.py. The settings file and the logs keep the project's name.
    exe_name = file_name(GAME, is_windows)
    build_output = os.path.join("out", "build", preset, exe_name)

    cxx_compiler = find_clangxx()

    cmake_configure_args = [
        f"-DCMAKE_PREFIX_PATH={sdk_dir}",
        f"-DCMAKE_CXX_COMPILER={cxx_compiler}",
        f"-DPython3_EXECUTABLE={sys.executable}",
        # Always set explicitly so switching between TU and vanilla builds doesn't
        # inherit a stale value from the CMake cache.
        f"-DSF3TSOEREBORN_TU={'ON' if args.tu else 'OFF'}",
    ]
    if shutil.which("sccache"):
        cmake_configure_args += [
            "-DCMAKE_CXX_COMPILER_LAUNCHER=sccache",
        ]

    stamp_path = os.path.join("out", "codegen.stamp")
    new_hash = compute_codegen_hash(load_manifest(manifest_path), manifest_path)
    # Both are written by codegen: sources.cmake is read at configure time (no
    # recomp library without it) and rexglue.cmake is include()d unconditionally.
    generated_present = all(
        os.path.exists(os.path.join("generated", f))
        for f in ("sources.cmake", "rexglue.cmake")
    )
    old_hash = None
    if os.path.exists(stamp_path):
        with open(stamp_path, "r") as f:
            old_hash = f.read().strip()

    # codegen re-stamps sdk_version into the manifest it was given, and the
    # CMake build can run codegen again on its own; blank it back out in the
    # working tree once building is over, even when it failed.
    try:
        if not args.force_codegen and new_hash == old_hash and generated_present:
            print("+ codegen inputs unchanged — skipping codegen (incremental build)")
        else:
            run([rexglue, "codegen", manifest_path], check=args.strict_codegen)

            os.makedirs("out", exist_ok=True)
            with open(stamp_path, "w") as f:
                f.write(new_hash)

        run(["cmake", "--preset", preset] + cmake_configure_args)
        run(["cmake", "--build", "--preset", preset, "--parallel", str(os.cpu_count() or 1)])
    finally:
        blank_manifest_sdk_version(manifest_path)

    # Only now, so a failed build leaves the last working game in place.
    if not os.path.isfile(build_output):
        print(f"error: the build ended without {build_output}", file=sys.stderr)
        sys.exit(1)
    staged_vulkan = os.path.join("out", "build", preset, VULKAN_RUNTIME_DIR)
    if os.path.isdir(staged_vulkan):
        print(f"+ cp -r {staged_vulkan} {VULKAN_RUNTIME_DIR}")
        shutil.copytree(staged_vulkan, VULKAN_RUNTIME_DIR, dirs_exist_ok=True)

    code = finish(build_output, exe_name, runtime_libs(is_windows, sdk_dir, build_type), is_windows)
    if code:
        sys.exit(code)

    if tu_version:
        print(
            f"\nBuilt with title update v{tu_version}. The matching patch is staged at "
            f"'{sibling_patch}'\nand is required at runtime — the loader re-applies it to "
            f"the base image on launch. Run with scripts/run.py."
        )


if __name__ == "__main__":
    main()

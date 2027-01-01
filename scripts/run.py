#!/usr/bin/env python3
import os
import sys
import platform
import subprocess

from game_name import GAME, OLD_GAME, file_name, tidy_old_game


def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    root = os.path.normpath(os.path.join(script_dir, ".."))

    is_windows = platform.system() == "Windows"

    exe_name = file_name(GAME, is_windows)
    exe_path = os.path.join(root, exe_name)

    if os.path.exists(exe_path):
        tidy_old_game(root, is_windows)  # a build couldn't while it was open
    else:
        # Updated, but the new build didn't finish: the last working game is still here under its old name.
        old_path = os.path.join(root, file_name(OLD_GAME, is_windows))
        if not os.path.exists(old_path) or os.path.getsize(old_path) == 0:
            print(f"error: '{exe_name}' not found — run Setup.bat (or scripts/build.py) first", file=sys.stderr)
            sys.exit(1)
        exe_path = old_path

    env = os.environ.copy()

    if platform.system() == "Linux":
        existing = env.get("LD_LIBRARY_PATH", "")
        env["LD_LIBRARY_PATH"] = root + (":" + existing if existing else "")
        env.setdefault("__NV_PRIME_RENDER_OFFLOAD", "1")
        env.setdefault("__VK_LAYER_NV_optimus", "NVIDIA_only")

    assets_path = os.path.join(root, "assets")
    cmd = [exe_path, "--game_data_root", assets_path, "--gpu_plugin=xenos", "--license_mask=1"]

    # Title-update builds need the TU's data files (per-language .str tables)
    # mounted as the update: device. scripts/build.py --tu extracts them to
    # update/; mount it when present (harmless for vanilla — it won't exist).
    update_path = os.path.join(root, "update")
    if os.path.isdir(update_path):
        cmd += ["--update_data_root", update_path]

    cmd += sys.argv[1:]
    sys.exit(subprocess.run(cmd, env=env).returncode)


if __name__ == "__main__":
    main()

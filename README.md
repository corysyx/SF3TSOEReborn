# Ultra Street Fighter 3 Third Strike Online

**A fan project.** Not made, approved or supported by Capcom. Street Fighter is a trademark of Capcom.
Made by CorySyx and Hearty from [SF3TSOEReborn](https://github.com/updeshxp/SF3TSOEReborn); the program's file is `USF3-Online.exe` (`USF3-Online` on Linux and macOS).
Its settings file and its logs keep the earlier name, `sf3tsoereborn`, so that nobody's settings are lost.

Static recompilation of **Street Fighter III: 3rd Strike Online Edition** (Xbox Live Arcade) for Windows
and Linux, built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk).

This project converts the Xbox 360 PowerPC `default.xex` into native x86_64 and arm64 executable at build time, then wraps it with a small host runtime (logging,
overlays, hooks) while visible rendering currently remains authoritative in the vendored RexGlue/Xenia graphics backend.

**You must own the game.** This project does **not** ship any copyrighted code, data, or assets. You provide your own legally dumped game.

## What You need to do to play

- A Street Fighter III: 3rd Strike Online Edition Xbox 360 STFS package. The expected title id
  is `58410B16`, and XBLA packages normally live under a path like:

```text
...\58410B16\000D0000\<long package file name>
```
- Title Update `tu00000003_00000000` with MediaID: `6981678F`

Do this:

1. Extract the release you just downloaded.
2. Run `USF3-Online` and select the xbla package and title update `tu00000003_00000000` when prompted.
3. Wait till all assets are extracted and game starts.

Finally, enjoy the game on your system.

## Building from scratch (development)

### 0. Install dependencies

#### Linux (Arch/CachyOS)
```bash
paru -S clang20 cmake ninja vulkan-headers
```

#### Windows
```powershell
scoop install llvm cmake ninja
```

### 1. Clone

```bash
git clone https://github.com/updeshxp/SF3TSOEReborn
cd SF3TSOEReborn
```

### 2. Download the ReXGlue SDK

```bash
python scripts/download-sdk.py --pinned
```

### 3. Provide your game

Place your legally dumped XBLA package into the current directory, then extract it into `assets/`:

```bash
python scripts/extract_game_xbla.py
```

### 4. Build

Use this script:

```bash
# Vanilla
python scripts/build.py --release

# Title Update
python scripts/build.py --release --tu /path/to/TU_*
```

### 5. Run

On Windows, start `USF3-Online.exe`. It finds the game in `assets/` next to it and goes online by itself. On Linux, or to pass options:

```bash
python scripts/run.py
```

This runs the freshly built executable with the correct CLI arguments
(`--game_data_root=assets`, `--gpu_plugin=xenos`, `--license_mask=1`).

Any extra arguments are forwarded to the executable, e.g.:

```bash
python scripts/run.py --vulkan_device 1
```

## Options

Options can be persisted by adding them to `sf3tsoereborn.toml` next to the game executable, for example:

```toml
vulkan_device = 1 # NVIDIA GPU
user_language = 1 # English
```

### Keyboard & mouse

Keyboard and mouse controls are enabled by default. All bindings are overridable in the **Esc** menu or `sf3tsoereborn.toml`. For example:

```toml
keybind_a = "J"
keybind_left_trigger = "O"
```

### Logging

The game writes logs into the `logs` directory by default, but you can configure it.

```bash
python scripts/run.py --log_file sf3tsoereborn.log --log_level debug
```

## Credits

- [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk)
- [TheDarkness](https://github.com/birabittoh/TheDarkness)
- [NocturneRecomp](https://github.com/birabittoh/NocturneRecomp)

## License

The host-side source in `src/`, build scripts, and CI config are available
under the MIT License.

The recompiled game code produced at build time contains symbols and logic
from the game and is **not** redistributable. Do not share
`default.xex`, the `generated/` directory, or any built binary that links
against them.

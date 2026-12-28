#!/usr/bin/env python3
"""Turns shaders/final_picture.hlsl into src/video/final_picture_shader.h, for Direct3D 12, and with --spirv final_picture.frag into
src/video/final_picture_spirv.h, for Vulkan. Only for people who change the shader. Both have to be made again then.

It uses Microsoft's compiler, d3dcompiler_47.dll, which every Windows 10 and 11 has.  Run:  python scripts/build_shaders.py
On another system `--blob FILE` takes a file that was compiled elsewhere (entry point main, ps_5_1, with
D3DCOMPILE_ENABLE_UNBOUNDED_DESCRIPTOR_TABLES), and `--source FILE` writes the source as one file for that.

--spirv needs glslangValidator and spirv-opt, which are in the Vulkan SDK and in most Linux systems.
"""
import argparse
import ctypes
import pathlib
import re
import subprocess
import tempfile

ROOT = pathlib.Path(__file__).resolve().parent.parent


def source():
    text = (ROOT / "shaders/final_picture.hlsl").read_text(encoding="utf-8")
    return re.sub(r'#include "(.*?)"', lambda m: (ROOT / "shaders" / m[1]).read_text(encoding="utf-8"), text)


def compiled(text):
    dll = ctypes.WinDLL("d3dcompiler_47.dll")
    code, errors, data = ctypes.c_void_p(), ctypes.c_void_p(), text.encode()

    def content(blob):
        table = ctypes.cast(ctypes.cast(blob, ctypes.POINTER(ctypes.c_void_p))[0], ctypes.POINTER(ctypes.c_void_p))
        at = ctypes.WINFUNCTYPE(ctypes.c_void_p, ctypes.c_void_p)(table[3])(blob)
        return ctypes.string_at(at, ctypes.WINFUNCTYPE(ctypes.c_size_t, ctypes.c_void_p)(table[4])(blob))

    optimize, unbounded = 1 << 15, 1 << 20
    result = dll.D3DCompile(data, ctypes.c_size_t(len(data)), b"final_picture.hlsl", None, None, b"main", b"ps_5_1",
                            optimize | unbounded, 0, ctypes.byref(code), ctypes.byref(errors))
    if errors:
        print(content(errors).decode(errors="replace"))
    if result < 0 or not code:
        raise SystemExit("The shader has mistakes.")
    return content(code)


def header(data, name, file, source_name):
    rows = "\n".join("    " + "".join(f"{b}," for b in data[i:i + 40]) for i in range(0, len(data), 40))
    (ROOT / "src/video" / file).write_text(
        f"// Made by scripts/build_shaders.py from shaders/{source_name}. Don't change it by hand.\n#pragma once\n\n"
        f"namespace sf3tsoereborn::video {{\n\n// clang-format off\ninline constexpr unsigned char {name}[] = {{\n"
        f"{rows}\n}};\n// clang-format on\n\n}}  // namespace sf3tsoereborn::video\n", encoding="utf-8", newline="\n")
    print(f"src/video/{file}: {len(data)} bytes")


def spirv():
    with tempfile.TemporaryDirectory() as folder:
        plain, small = pathlib.Path(folder) / "plain.spv", pathlib.Path(folder) / "small.spv"
        subprocess.run(["glslangValidator", "--target-env", "vulkan1.0", f"-I{ROOT / 'shaders'}", str(ROOT / "shaders/final_picture.frag"),
                        "-o", str(plain)], check=True)
        subprocess.run(["spirv-opt", "--target-env=vulkan1.0", "-O", "--strip-debug", str(plain), "-o", str(small)], check=True)
        return small.read_bytes()


def main():
    arguments = argparse.ArgumentParser(description=__doc__)
    arguments.add_argument("--blob", type=pathlib.Path)
    arguments.add_argument("--source", type=pathlib.Path)
    arguments.add_argument("--spirv", action="store_true")
    chosen = arguments.parse_args()
    if chosen.spirv:
        header(spirv(), "kFinalPictureSpirv", "final_picture_spirv.h", "final_picture.frag")
        return
    if chosen.source:
        chosen.source.write_text(source(), encoding="utf-8")
        return
    data = chosen.blob.read_bytes() if chosen.blob else compiled(source())
    if data[:4] != b"DXBC":
        raise SystemExit("That isn't a compiled shader.")
    header(data, "kFinalPictureShader", "final_picture_shader.h", "final_picture.hlsl")


main()

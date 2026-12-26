#!/usr/bin/env python3
"""See and hear the console without a console.

    python3 tools/preview.py [out-dir]      (default: build/preview)

Compiles the real renderer, game logic and synthesizer from firmware/src on this computer and writes
every screen as PNG (x4), contact sheets, and every sound as WAV. The tests use the same functions.
Needs clang++ (or $CXX) and one earlier `pio run`, which downloads Adafruit GFX.
"""

import os
import struct
import subprocess
import sys
import tempfile
import zlib
from concurrent.futures import ThreadPoolExecutor
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "firmware" / "src"
SCREENS = ROOT / "tools" / "screens"
GFX = ROOT / "firmware" / ".pio" / "libdeps" / "xiaomiao" / "Adafruit GFX Library"
CXX = os.environ.get("CXX", "clang++")

# Portable modules: no Arduino, no graphics.
SOUND = [SRC / "sound_score.cpp", SRC / "synth_engine.cpp"]
GAME = sorted(SRC.glob("world_*.cpp")) + [
    SRC / f"{name}.cpp" for name in ("pet_world", "buddy_dna", "ble_proximity", "sensors", "songbook", "secrets")
]
# Everything that draws.
RENDER = sorted(SRC.glob("scene_*.cpp")) + sorted(SRC.glob("ui_*.cpp")) + [
    SRC / f"{name}.cpp" for name in ("buddy_art", "buddy_sprites", "pixel_art")
]


# The graphics library and what draws with it see a tiny stand-in for the Arduino core.
ARDUINO = ["-DARDUINO=100", f"-I{SCREENS / 'stubs'}", "-isystem", str(GFX), "-Wno-unused-parameter"]


def build(sources, binary, flags=(), libs=()):
    """Compiles each source in parallel and links `binary`. Warnings in our own code are errors."""
    binary = Path(binary)

    def compile_one(item):
        index, source = item
        obj = binary.parent / f"{binary.name}_{index}_{source.stem}.o"
        strict = ["-w"] if source.is_relative_to(GFX) else ["-Wall", "-Wextra", "-Werror"]
        draws = source in RENDER or source.is_relative_to(GFX) or source.is_relative_to(SCREENS)
        cmd = [CXX, "-std=c++17", "-O2", *strict, f"-I{SRC}", *(ARDUINO if draws else []), *flags,
               "-c", str(source), "-o", str(obj)]
        done = subprocess.run(cmd, capture_output=True, text=True)
        if done.returncode != 0:
            raise RuntimeError(f"{source}:\n{done.stderr}")
        return str(obj)

    with ThreadPoolExecutor() as pool:
        objects = list(pool.map(compile_one, enumerate(sources)))
    subprocess.run([CXX, *objects, *libs, "-o", str(binary)], check=True)
    return binary


def render_screens(work_dir, out_dir=None):
    """Draws every screen; returns {name: crc32 of the pixels}."""
    binary = build([GFX / "Adafruit_GFX.cpp", SCREENS / "render_screens.cpp", *RENDER, *GAME],
                   Path(work_dir) / "render_screens", libs=["-lz"])
    out = subprocess.run([str(binary), *([str(out_dir)] if out_dir else [])], check=True, capture_output=True, text=True)
    return dict(line.split() for line in out.stdout.splitlines())


def render_sounds(work_dir, out_dir):
    binary = build([ROOT / "tools" / "sounds" / "render_sounds.cpp", *SOUND, *GAME], Path(work_dir) / "render_sounds",
                   [f"-I{ROOT / 'tests' / 'cpp'}"])  # the simulated consoles of the tests play the songs
    subprocess.run([str(binary), str(out_dir)], check=True)


def read_png(path):
    data, pos, packed = path.read_bytes(), 8, b""
    while pos < len(data):
        size, kind = struct.unpack(">I4s", data[pos:pos + 8])
        body = data[pos + 8:pos + 8 + size]
        if kind == b"IHDR":
            width, height = struct.unpack(">II", body[:8])
        elif kind == b"IDAT":
            packed += body
        pos += 12 + size
    raw, stride = zlib.decompress(packed), width * 3 + 1
    return width, height, [raw[y * stride + 1:(y + 1) * stride] for y in range(height)]


def write_png(path, width, rows):
    def chunk(kind, body):
        return struct.pack(">I", len(body)) + kind + body + struct.pack(">I", zlib.crc32(kind + body))

    header = struct.pack(">IIBBBBB", width, len(rows), 8, 2, 0, 0, 0)
    pixels = zlib.compress(b"".join(b"\0" + row for row in rows), 9)
    path.write_bytes(b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", header) + chunk(b"IDAT", pixels) + chunk(b"IEND", b""))


def contact_sheet(files, out, columns=5, shrink=2, gap=8):
    """Tiles screenshots of the same size (made x4, so shrink=2 shows them at x2)."""
    images = []
    for file in files:
        width, height, rows = read_png(file)
        images.append([b"".join(row[x * 3:x * 3 + 3] for x in range(0, width, shrink)) for row in rows[::shrink]])
    width, height = len(images[0][0]) // 3, len(images[0])
    grey = b"\x40\x40\x60"
    total = columns * (width + gap) + gap
    rows = [grey * total] * gap
    for start in range(0, len(images), columns):
        line = images[start:start + columns]
        for y in range(height):
            cells = [image[y] for image in line] + [grey * width] * (columns - len(line))
            rows.append(grey * gap + b"".join(cell + grey * gap for cell in cells))
        rows += [grey * total] * gap
    write_png(Path(out), total, rows)


SHEETS = {
    "sheet_1_home": ("egg_", "hatched", "home_", "wipe_"),
    "sheet_2_friends": ("duo", "trio", "five_", "visitor"),
    "sheet_3_games": ("feed", "music", "band_"),
    "sheet_4_me": ("me_", "reset_", "sticker_", "hint_"),
    "sheet_5_secrets": ("secret_",),
    "sheet_6_buddies": ("kind_",),
    "sheet_7_acts": ("act_",),
}
LAYOUT = {"sheet_5_secrets": (4, 2), "sheet_6_buddies": (6, 2), "sheet_7_acts": (18, 4)}  # columns, shrink
COVER = ("egg_almost", "home_day", "trio_party", "band_my_melody", "secret_05_shades_a", "secret_12_fireworks_b")


def main():
    out = Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "preview"
    screens, sounds = out / "screens", out / "sounds"
    screens.mkdir(parents=True, exist_ok=True)
    sounds.mkdir(parents=True, exist_ok=True)
    if not GFX.exists():
        sys.exit("Adafruit GFX is missing: run `pio run -d firmware` once")
    with tempfile.TemporaryDirectory() as work:
        names = render_screens(work, screens)
        render_sounds(work, sounds)
    for sheet, prefixes in SHEETS.items():
        files = [screens / f"{name}.png" for name in names if name.startswith(prefixes)]
        columns, shrink = LAYOUT.get(sheet, (5, 2))
        contact_sheet(files, out / f"{sheet}.png", columns, shrink)
    contact_sheet([screens / f"{name}.png" for name in COVER], out / "cover.png", columns=3)
    print(f"{len(names)} screens and {len(list(sounds.glob('*.wav')))} sounds in {out}")


if __name__ == "__main__":
    main()

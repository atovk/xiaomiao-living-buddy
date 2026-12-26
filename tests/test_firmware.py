"""Runs everything that can be checked without a console.

    python3 -m unittest discover -s tests

After an intended change of the picture: look at `python3 tools/preview.py`, then
UPDATE_SCREENS=1 python3 -m unittest discover -s tests
"""

import os
import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / "tools"))

import preview  # noqa: E402

SRC = preview.SRC
CPP = ROOT / "tests" / "cpp"
GOLDEN = ROOT / "tests" / "screens.golden"
SANITIZE = ["-O1", "-g", "-fsanitize=address,undefined", "-fno-sanitize-recover=undefined"]


def code_of(path):
    """Source text without comments."""
    text = re.sub(r"/\*.*?\*/", "", path.read_text(), flags=re.S)
    return re.sub(r"//[^\n]*", "", text)


class PortableCode(unittest.TestCase):
    def run_cpp(self, name, sources, sanitize=True):
        flags = [f"-I{CPP}", *(SANITIZE if sanitize else [])]
        with tempfile.TemporaryDirectory() as tmp:
            binary = preview.build([CPP / f"{name}.cpp", *sources], Path(tmp) / name, flags,
                                   SANITIZE[2:] if sanitize else [])
            done = subprocess.run([str(binary)], capture_output=True, text=True)
        self.assertEqual(done.returncode, 0, f"\n{done.stdout}{done.stderr}")

    def test_core(self):
        self.run_cpp("test_core", preview.GAME)

    def test_world(self):
        self.run_cpp("test_world", preview.GAME)

    def test_friends(self):
        self.run_cpp("test_friends", preview.GAME)

    def test_sound(self):
        # Optimised: it analyses minutes of audio.
        self.run_cpp("test_sound", [*preview.SOUND, SRC / "secrets.cpp", SRC / "songbook.cpp"], sanitize=False)


class Screens(unittest.TestCase):
    def test_every_screen_looks_as_approved(self):
        if not preview.GFX.exists():
            self.skipTest("Adafruit GFX is missing: run `pio run -d firmware` once")
        with tempfile.TemporaryDirectory() as tmp:
            now = preview.render_screens(tmp)  # fails when a screen stays empty
        if os.environ.get("UPDATE_SCREENS"):
            GOLDEN.write_text("".join(f"{name} {crc}\n" for name, crc in now.items()))
        approved = dict(line.split() for line in GOLDEN.read_text().splitlines())
        changed = sorted(name for name in now.keys() | approved.keys() if now.get(name) != approved.get(name))
        self.assertEqual(changed, [], "these screens changed; look at them with tools/preview.py")

    def test_nothing_is_painted_as_a_solid_area(self):
        # The panel shifts colours badly on areas: thin lines on black only.
        for path in preview.RENDER:
            for forbidden in ("fillCircle(", "fillRect(", "fillRoundRect(", "fillTriangle("):
                self.assertNotIn(forbidden, code_of(path), path.name)

    def test_colours_live_in_the_theme(self):
        for path in preview.RENDER:
            if path.name in ("ui_theme.cpp", "buddy_sprites.cpp"):
                continue
            self.assertIsNone(re.search(r"\brgb565\(\s*\d", code_of(path)), f"{path.name} mixes its own colour")

    def test_no_words_on_the_screen(self):
        # The players cannot read. Letters are only the ones printed on the buttons.
        for path in preview.RENDER:
            for text in re.findall(r"(?:print|println|drawText)\(\s*\"([^\"]*)\"", code_of(path)):
                self.assertIsNone(re.search(r"[A-Za-z]{3,}", text), f"{path.name}: {text!r}")


class Hardware(unittest.TestCase):
    def constants(self, name):
        return dict(re.findall(r"constexpr uint8_t (\w+) = (\w+);", (SRC / name).read_text()))

    def test_pins(self):
        board = self.constants("hardware.h")
        expected = {
            "PIN_TFT_SCLK": 18, "PIN_TFT_MOSI": 23, "PIN_TFT_CS": 5, "PIN_TFT_DC": 4, "PIN_TFT_RST": 19,
            "PIN_BTN_UP": 2, "PIN_BTN_DOWN": 13, "PIN_BTN_LEFT": 27, "PIN_BTN_RIGHT": 35, "PIN_BTN_A": 34, "PIN_BTN_B": 12,
            "PIN_BUZZER": 14, "PIN_I2S_BCLK": 25, "PIN_I2S_WS": 32, "PIN_I2S_DOUT": 33,
        }
        self.assertEqual({name: board.get(name) for name in expected}, {k: str(v) for k, v in expected.items()})
        sensors = self.constants("sensors.h")
        expected = {
            "PIN_I2C_SCL": "15", "PIN_I2C_SDA": "21", "I2C_ADDR_IMU": "0x68", "I2C_ADDR_GD32_LED": "0x40",
            "PIN_ADC_LIGHT": "36", "PIN_ADC_TEMP": "39", "PIN_ADC_EXT_MIC": "26",
        }
        self.assertEqual({name: sensors.get(name) for name in expected}, expected)
        # The sound driver owns the same pins.
        speaker = self.constants("sound_synth.cpp")
        self.assertEqual(
            [speaker[k] for k in ("PIN_PASSIVE_BUZZER", "PIN_SPK_BCLK", "PIN_SPK_WS", "PIN_SPK_DOUT")],
            [board[k] for k in ("PIN_BUZZER", "PIN_I2S_BCLK", "PIN_I2S_WS", "PIN_I2S_DOUT")])

    def test_partitions_keep_the_factory_layout(self):
        self.assertIn("factory,app,factory,0x10000,0x1E0000", (ROOT / "firmware" / "partitions.csv").read_text())


if __name__ == "__main__":
    unittest.main()

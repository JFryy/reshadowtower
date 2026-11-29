import os
import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


class CheatsTest(unittest.TestCase):
    def test_parse_and_apply(self):
        with tempfile.TemporaryDirectory() as directory:
            executable = Path(directory) / "cheats"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-I", str(ROOT / "src"),
                            str(ROOT / "tests/cheats_test.c"), str(ROOT / "src/cheats.c"), "-o", str(executable)],
                           check=True)
            result = subprocess.run([str(executable), str(ROOT / "assets/cheats/SLUS-00863.cht")],
                                    capture_output=True, text=True, check=False, env=os.environ)
            self.assertEqual(result.returncode, 0, result.stderr)

    def test_vblank_applies_cheats(self):
        patch = (ROOT / "patches/runtime-input.patch").read_text(encoding="utf-8")
        self.assertIn("+    shadowtower_cheats_vblank();\n", patch)


if __name__ == "__main__":
    unittest.main()

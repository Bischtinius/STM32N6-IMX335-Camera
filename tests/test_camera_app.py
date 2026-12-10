import subprocess
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / "firmware" / "Appli" / "Core"


class CameraAppTests(unittest.TestCase):
    def test_transfer_blinks_blue_preserves_green_and_returns_without_success_flashes(self):
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "camera-app"
            subprocess.run([
                "cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                "-I", str(ROOT / "tests" / "fake_hal"), "-I", str(CORE / "Inc"),
                str(ROOT / "tests" / "camera_app_harness.c"),
                str(CORE / "Src" / "camera_app.c"),
                str(CORE / "Src" / "camera_preprocess.c"), "-lm", "-o", str(binary),
            ], check=True)
            for mode in ("success", "failure", "isp-failure"):
                with self.subTest(mode=mode):
                    subprocess.run([str(binary), mode], check=True, timeout=5)

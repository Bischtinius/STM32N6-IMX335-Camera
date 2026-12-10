import ctypes
import random
import subprocess
import tempfile
import unittest
from pathlib import Path

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
CORE = ROOT / "firmware" / "Appli" / "Core"


class CameraPreprocessTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        cls.temp = tempfile.TemporaryDirectory()
        library = Path(cls.temp.name) / "preprocess.so"
        subprocess.run([
            "cc", "-std=c11", "-Wall", "-Wextra", "-Werror", "-shared", "-fPIC",
            "-I", str(CORE / "Inc"), str(CORE / "Src" / "camera_preprocess.c"),
            "-lm", "-o", str(library),
        ], check=True)
        cls.lib = ctypes.CDLL(str(library))
        cls.lib.camera_preprocess.restype = ctypes.c_bool
        cls.lib.camera_preprocess.argtypes = [ctypes.c_void_p, ctypes.c_uint16, ctypes.c_uint16,
                                             ctypes.c_size_t, ctypes.c_void_p, ctypes.c_size_t,
                                             ctypes.c_void_p]
        cls.lib.camera_histogram.argtypes = [ctypes.c_void_p, ctypes.c_size_t, ctypes.c_void_p]

    @classmethod
    def tearDownClass(cls):
        cls.temp.cleanup()

    def process(self, width, height, pixels, stride=None):
        stride = stride or width * 3
        source = ctypes.create_string_buffer(pixels)
        workspace = ctypes.create_string_buffer(height * 64 * 3)
        output = ctypes.create_string_buffer(64 * 64 * 3)
        self.assertTrue(self.lib.camera_preprocess(source, width, height, stride, workspace,
                                                   len(workspace), output))
        return output.raw

    def test_matches_pillow_for_odd_and_downsampled_images(self):
        rng = random.Random(317)
        for width, height in [(1, 1), (13, 9), (64, 64), (81, 102), (211, 151), (320, 240)]:
            with self.subTest(width=width, height=height):
                pixels = rng.randbytes(width * height * 3)
                result = self.process(width, height, pixels)
                side = min(width, height)
                left, top = (width - side) // 2, (height - side) // 2
                expected = Image.frombytes("RGB", (width, height), pixels).resize(
                    (64, 64), Image.Resampling.BILINEAR,
                    box=(left, top, left + side, top + side)).tobytes()
                self.assertLessEqual(max(abs(a - b) for a, b in zip(result, expected)), 1)

    def test_stride_center_and_histogram(self):
        row = bytes([255, 0, 0, 10, 20, 30, 40, 50, 60, 0, 0, 255]) + b"pad"
        result = self.process(4, 2, row * 2, stride=15)
        expected = Image.frombytes("RGB", (4, 2), row[:12] * 2).resize(
            (64, 64), Image.Resampling.BILINEAR, box=(1, 0, 3, 2)).tobytes()
        self.assertLessEqual(max(abs(a - b) for a, b in zip(result, expected)), 1)
        counts = ((ctypes.c_uint32 * 256) * 3)()
        self.lib.camera_histogram(ctypes.create_string_buffer(result), 4096, counts)
        self.assertEqual([sum(channel) for channel in counts], [4096] * 3)
        for channel in range(3):
            expected = [0] * 256
            for value in result[channel::3]:
                expected[value] += 1
            self.assertEqual(list(counts[channel]), expected)

    def test_full_frame_histogram_does_not_overflow(self):
        counts = ((ctypes.c_uint32 * 256) * 3)()
        pixels = ctypes.create_string_buffer(bytes([12, 34, 56]) * 76800)
        self.lib.camera_histogram(pixels, 76800, counts)
        self.assertEqual([sum(channel) for channel in counts], [76800] * 3)
        self.assertEqual([counts[c][value] for c, value in enumerate((12, 34, 56))],
                         [76800] * 3)

    def test_rejects_short_stride_and_workspace(self):
        frame = ctypes.create_string_buffer(12)
        output = ctypes.create_string_buffer(64 * 64 * 3)
        workspace = ctypes.create_string_buffer(2 * 64 * 3)
        self.assertFalse(self.lib.camera_preprocess(frame, 2, 2, 5, workspace,
                                                    len(workspace), output))
        self.assertFalse(self.lib.camera_preprocess(frame, 2, 2, 6, workspace,
                                                    len(workspace) - 1, output))


if __name__ == "__main__":
    unittest.main()

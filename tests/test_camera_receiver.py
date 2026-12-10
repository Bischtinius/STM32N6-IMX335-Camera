import importlib.util
import subprocess
import tempfile
import unittest
import zlib
from pathlib import Path
from unittest.mock import patch

from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
spec = importlib.util.spec_from_file_location("camera_receiver", ROOT / "camera_receiver.py")
receiver = importlib.util.module_from_spec(spec)
spec.loader.exec_module(receiver)


class FakePort:
    def __init__(self, data):
        self.data = data
        self.writes = []

    def read(self, size):
        part, self.data = self.data[:size], self.data[size:]
        return part

    def write(self, data):
        self.writes.append(data)
        return len(data)


def packet(pixels, capture_id=123, *, bad_crc=False, wrong_histogram=False):
    bins = [0] * 768
    for index, value in enumerate(pixels):
        bins[(index % 3) * 256 + value] += 1
    if wrong_histogram:
        bins[0] += 1
    body = pixels + receiver.HISTOGRAM.pack(*bins)
    checksum = zlib.crc32(body) ^ int(bad_crc)
    return receiver.HEADER.pack(receiver.MAGIC, capture_id, 320, 240, receiver.RGB888,
                                len(pixels), receiver.HISTOGRAM.size, checksum) + body


class CameraReceiverTests(unittest.TestCase):
    def test_firmware_packet_is_accepted_by_receiver(self):
        core = ROOT / "firmware" / "Appli" / "Core"
        with tempfile.TemporaryDirectory() as directory:
            binary = Path(directory) / "sender"
            subprocess.run(["cc", "-std=c11", "-Wall", "-Wextra", "-Werror",
                            "-I", str(ROOT / "tests" / "fake_hal"), "-I", str(core / "Inc"),
                            str(ROOT / "tests" / "camera_transfer_harness.c"),
                            str(core / "Src" / "camera_transfer.c"), "-o", str(binary)], check=True)
            packet_bytes = subprocess.run([str(binary)], capture_output=True, check=True).stdout
            port = FakePort(packet_bytes)
            path = receiver.receive_capture(port, directory)
            with Image.open(path) as image:
                self.assertEqual(image.tobytes(), bytes((i * 19) % 256
                                                        for i in range(receiver.IMAGE_BYTES)))
            self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 1)])
            for mode in ("delayed", "wrap", "no-service", "solid"):
                with self.subTest(mode=mode):
                    result = subprocess.run([str(binary), mode], capture_output=True,
                                            check=True, timeout=5)
                    if mode == "solid":
                        solid_port = FakePort(result.stdout)
                        solid_path = receiver.receive_capture(solid_port, directory)
                        with Image.open(solid_path) as image:
                            self.assertEqual(image.tobytes(), bytes([12, 34, 56]) * 76800)
                    else:
                        self.assertEqual(result.stdout, packet_bytes)
            for mode in ("missing", "partial", "rejected", "uart-error", "tx-timeout"):
                with self.subTest(mode=mode):
                    result = subprocess.run([str(binary), mode], capture_output=True, timeout=5)
                    self.assertEqual(result.returncode, 1)

    def test_valid_image_is_saved_losslessly_before_acknowledgment(self):
        pixels = bytes((i * 19) % 256 for i in range(receiver.IMAGE_BYTES))
        port = FakePort(b"noise" + packet(pixels))
        with tempfile.TemporaryDirectory() as directory:
            path = receiver.receive_capture(port, directory)
            with Image.open(path) as image:
                self.assertEqual(image.mode, "RGB")
                self.assertEqual(image.size, (320, 240))
                self.assertEqual(image.tobytes(), pixels)
        self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 1)])

    def test_corruption_mismatch_and_truncation_are_rejected(self):
        pixels = bytes([12, 34, 56]) * 76800
        for data in (packet(pixels, bad_crc=True), packet(pixels, wrong_histogram=True),
                     packet(pixels)[:-5]):
            with self.subTest(length=len(data)), tempfile.TemporaryDirectory() as directory:
                port = FakePort(data)
                with self.assertRaises(receiver.CaptureError):
                    receiver.receive_capture(port, directory)
                self.assertEqual(list(Path(directory).iterdir()), [])
                self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 0)])

    def test_rejects_invalid_lengths_and_recovers(self):
        pixels = bytes([1, 2, 3]) * 76800
        invalid = receiver.HEADER.pack(receiver.MAGIC, 1, 320, 240, receiver.RGB888,
                                       999999, receiver.HISTOGRAM.size, 0)
        port = FakePort(invalid + packet(pixels, capture_id=2))
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(receiver.CaptureError):
                receiver.receive_capture(port, directory)
            self.assertTrue(receiver.receive_capture(port, directory).is_file())
        self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 1, 0),
                                       receiver.ACK.pack(b"ACK2", 2, 1)])

    def test_save_failure_gets_negative_acknowledgment(self):
        pixels = bytes([1, 2, 3]) * 76800
        port = FakePort(packet(pixels))
        with tempfile.TemporaryDirectory() as directory:
            target = Path(directory) / "not-a-directory"
            target.write_bytes(b"existing data")
            with self.assertRaises(receiver.CaptureError):
                receiver.receive_capture(port, target)
            self.assertEqual(target.read_bytes(), b"existing data")
        self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 0)])

    def test_fragmented_reads_preserve_packet_and_acknowledgment(self):
        pixels = bytes([1, 2, 3]) * 76800
        port = FakePort(b"CAM" + packet(pixels))
        read = port.read
        port.read = lambda size: read(min(size, 7))
        with tempfile.TemporaryDirectory() as directory:
            path = receiver.receive_capture(port, directory)
            with Image.open(path) as image:
                self.assertEqual(image.tobytes(), pixels)
        self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 1)])

    def test_truncated_header_cannot_acknowledge_unknown_capture(self):
        port = FakePort(receiver.MAGIC + b"\x7b")
        with tempfile.TemporaryDirectory() as directory:
            with self.assertRaises(receiver.CaptureError):
                receiver.receive_capture(port, directory)
            self.assertEqual(list(Path(directory).iterdir()), [])
        self.assertEqual(port.writes, [])

    def test_partial_png_is_removed_and_rejected_when_close_fails(self):
        pixels = bytes([1, 2, 3]) * 76800
        port = FakePort(packet(pixels))
        open_path = Path.open

        class CloseFailure:
            def __init__(self, path, *args, **kwargs):
                self.output = open_path(path, *args, **kwargs)

            def __enter__(self):
                return self.output

            def __exit__(self, *args):
                self.output.close()
                raise OSError("close failed")

        with tempfile.TemporaryDirectory() as directory:
            with patch.object(receiver.Path, "open",
                              lambda path, *args, **kwargs: CloseFailure(path, *args, **kwargs)):
                with self.assertRaisesRegex(receiver.CaptureError, "close failed"):
                    receiver.receive_capture(port, directory)
            self.assertEqual(list(Path(directory).iterdir()), [])
        self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 0)])

    def test_acknowledgment_failure_keeps_verified_png_without_negative_ack(self):
        pixels = bytes([1, 2, 3]) * 76800
        for error in (None, OSError("write failed")):
            with self.subTest(error=error), tempfile.TemporaryDirectory() as directory:
                port = FakePort(packet(pixels))

                def write(data):
                    paths = list(Path(directory).glob("*.png"))
                    self.assertEqual(len(paths), 1)
                    with Image.open(paths[0]) as image:
                        self.assertEqual(image.tobytes(), pixels)
                    port.writes.append(data)
                    if error is not None:
                        raise error
                    return receiver.ACK.size - 1

                port.write = write
                with self.assertRaises(OSError if error else receiver.CaptureError):
                    receiver.receive_capture(port, directory)
                self.assertEqual(len(list(Path(directory).glob("*.png"))), 1)
                self.assertEqual(port.writes, [receiver.ACK.pack(b"ACK2", 123, 1)])


if __name__ == "__main__":
    unittest.main()

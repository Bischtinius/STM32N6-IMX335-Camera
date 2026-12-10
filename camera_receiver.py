#!/usr/bin/env python3
"""Receive and verify center-cropped, resized 64×64 camera images over UART."""

import argparse
import struct
import sys
import uuid
import zlib
from pathlib import Path

from PIL import Image

MAGIC = b"CAM1"
HEADER = struct.Struct("<4sIHHBIII")
ACK = struct.Struct("<4sIB")
WIDTH = HEIGHT = 64
RGB888 = 1
IMAGE_BYTES = WIDTH * HEIGHT * 3
HISTOGRAM = struct.Struct("<768H")
BAUD_RATE = 57600


class CaptureError(Exception):
    """A capture was incomplete, corrupt, or could not be saved."""


def read_exact(port, size):
    """Read exactly size bytes, raising on an idle timeout."""
    chunks = bytearray()
    while len(chunks) < size:
        chunk = port.read(size - len(chunks))
        if not chunk:
            raise CaptureError("serial read timed out")
        chunks.extend(chunk)
    return bytes(chunks)


def find_magic(port):
    """Find a packet start while discarding bytes from a previous transfer."""
    window = bytearray()
    while True:
        chunk = port.read(1)
        if not chunk:
            continue
        window.extend(chunk)
        del window[:-len(MAGIC)]
        if window == MAGIC:
            return


def receive_capture(port, directory):
    """Validate and save one capture, then acknowledge the board.

    Acknowledgment write failures propagate even if the PNG was saved.
    """
    find_magic(port)
    capture_id = None
    try:
        header = MAGIC + read_exact(port, HEADER.size - len(MAGIC))
        _, capture_id, width, height, pixel_format, image_size, hist_size, crc = HEADER.unpack(header)
        if (width, height, pixel_format, image_size, hist_size) != (
                WIDTH, HEIGHT, RGB888, IMAGE_BYTES, HISTOGRAM.size):
            raise CaptureError("invalid capture dimensions, format, or payload size")
        payload = read_exact(port, image_size + hist_size)
        if zlib.crc32(payload) != crc:
            raise CaptureError("payload checksum mismatch")
        pixels = payload[:image_size]
        expected = [0] * 768
        for index, value in enumerate(pixels):
            expected[(index % 3) * 256 + value] += 1
        if tuple(expected) != HISTOGRAM.unpack(payload[image_size:]):
            raise CaptureError("histogram does not match image")

        try:
            directory = Path(directory)
            directory.mkdir(parents=True, exist_ok=True)
            path = directory / f"capture-{capture_id:08x}-{uuid.uuid4().hex}.png"
            output = path.open("xb")
            try:
                with output:
                    Image.frombytes("RGB", (width, height), pixels).save(output, format="PNG")
            except Exception:
                path.unlink(missing_ok=True)
                raise
        except (OSError, ValueError) as exc:
            raise CaptureError(f"failed to save image: {exc}") from exc
    except CaptureError:
        if capture_id is not None:
            port.write(ACK.pack(b"ACK1", capture_id, 0))
        raise

    if port.write(ACK.pack(b"ACK1", capture_id, 1)) != ACK.size:
        raise CaptureError(f"image saved to {path}, but acknowledgment was incomplete")
    return path


def main():
    """Run the serial receiver until interrupted."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("port", help="ST-LINK virtual COM port")
    parser.add_argument("output", type=Path, help="directory for captured PNG images")
    args = parser.parse_args()
    try:
        import serial
    except ImportError as exc:
        print(f"Receiver error: {exc}", file=sys.stderr)
        return 1
    try:
        with serial.Serial(args.port, BAUD_RATE, timeout=2, write_timeout=2) as port:
            print(f"Listening on {args.port}; press Ctrl+C to stop.", flush=True)
            while True:
                try:
                    path = receive_capture(port, args.output)
                    print(f"Saved and verified {path}", flush=True)
                except CaptureError as exc:
                    print(f"Capture rejected: {exc}", file=sys.stderr, flush=True)
    except KeyboardInterrupt:
        return 0
    except (OSError, serial.SerialException) as exc:
        print(f"Receiver error: {exc}", file=sys.stderr)
        return 1


if __name__ == "__main__":
    sys.exit(main())

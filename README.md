# STM32N6 camera test

Minimal test firmware for a **NUCLEO-N657X0-Q** with an **INNO-MAKER CAM-IMX335-5MP**.
Press B1 to capture an image; a Python receiver validates it and saves a PNG.

The ISP produces a 320×240 RGB888 frame. The demo sends that frame without
further cropping or resizing, plus its histogram, over the ST-LINK virtual COM
port. This is not the sensor's full-resolution frame.

## Requirements

- STM32Cube CLI with CMake, Ninja, GNU Arm tools, and STM32CubeProgrammer.
- Python 3.10 or later.
- Nucleo external-flash loader `MX25UM51245G_STM32N6570-NUCLEO.stldr`.

The firmware uses the checked-in HAL, BSP, FSBL, and camera middleware. See
`THIRD_PARTY_NOTICES.md` and the upstream license files before redistributing.

## Build and flash

Add `cube`, `ninja`, `arm-none-eabi-gcc`, and `STM32_Programmer_CLI` to `PATH`.
Use the GNU Arm toolchain and Ninja installed with STM32Cube.
From `firmware/`:

```sh
cube cmake --preset Debug
cube cmake --build --preset Debug
```

Power off the board and camera. For development boot, set JP1 pins 1–2 and JP2
pins 2–3, then power on and flash both images:

```sh
STM32_Programmer_CLI -c port=SWD mode=UR \
  -el /path/to/MX25UM51245G_STM32N6570-NUCLEO.stldr \
  -d build/Debug/FSBL/FSBL-trusted.bin 0x70000000 -v \
  -d build/Debug/Appli/Appli-trusted.bin 0x70100000 -v
```

Power off again. Set JP1 and JP2 pins 1–2 for flash boot, then fully power-cycle
the board and camera. Wait for steady green.

## Capture one image

From the repository root, install the receiver requirements and start it:

```sh
python3 -m venv .venv
.venv/bin/python -m pip install -r requirements.txt
.venv/bin/python camera_receiver.py /dev/ttyACM0 captures
```

Press and release B1. The receiver reports the saved PNG path. Use the serial
device assigned by your operating system if it is not `/dev/ttyACM0`. Close
other serial programs first.

The link uses 115,200 baud, 8N1, without flow control. Each transfer takes about
21 seconds. The receiver validates the
packet CRC and histogram before saving. It sends an acknowledgment so the board
can report transfer success.

Firmware and receiver use the CAM2 protocol with 32-bit histogram bins. Update
both together; the previous CAM1 receiver is incompatible.

## Verify the code without hardware

Install a host C compiler (`cc`) alongside the Python requirements.

```sh
.venv/bin/python -m unittest discover -s tests -v
```

## Hardware constraints

- Fully power-cycle the board and camera before starting. MCU reset is not a
  supported camera restart.
- Keep DCMIPP master access secure and privileged, the CPU data cache disabled,
  the 20 MHz CSI reference, and the Pipe 2 red/blue swap.
- The ISP must continue to be serviced while waiting for the snapshot and during
  serial transfer.
- Flash boot uses the FSBL and application images; flash and verify both.

## Source map

- `firmware/Appli/Core/Src/camera_app.c`: B1, LEDs, and capture workflow.
- `firmware/Appli/Core/Src/camera_capture.c`: sensor, ISP, and snapshot setup.
- `firmware/Appli/Core/Src/camera_transfer.c`: UART protocol.
- `firmware/Appli/Core/Src/camera_preprocess.c`: histogram and unused crop/resize helper.
- `camera_receiver.py`: host-side validation and PNG saving.

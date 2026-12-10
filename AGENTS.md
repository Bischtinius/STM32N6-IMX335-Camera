# Project instructions

This repository is a camera test for the NUCLEO-N657X0-Q and INNO-MAKER
CAM-IMX335-5MP. Do not add inference, dataset, dashboard, or general board
support code.

- Keep the B1 capture trigger, status LEDs, serial transfer, and host receiver.
- Preserve the tested cold-start camera setup, ISP service loop, secure and
  privileged DCMIPP master access, disabled CPU data cache, and RGB swap.
- Require a full board-and-camera power cycle before startup. MCU reset is not
  a supported recovery method.
- The application sends the 320×240 RGB888 ISP frame without further cropping
  or resizing. Do not describe it as the sensor's full-resolution frame.
- Build and test using the commands in `README.md`.
- Preserve upstream copyright and license files. The root MIT license applies
  only to project-owned code, not bundled ST components.
- Never flash the board without asking the user to switch to development boot.

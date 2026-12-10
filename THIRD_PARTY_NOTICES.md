# Third-party notices

The root `LICENSE` applies only to original project files. Keep each component's
upstream license and copyright notices with its source.

- **STM32N6 HAL and Nucleo BSP:** source is in `firmware/Drivers/`. The HAL
  component notice is `firmware/Drivers/STM32N6xx_HAL_Driver/LICENSE.txt`.
  The checked-in HAL corresponds to STM32CubeN6 V1.4.1 / HAL 1.4.0. The notice
  specifies BSD-3-Clause when no package license is supplied.
- **CMSIS:** source is in `firmware/Drivers/CMSIS/`; see its `LICENSE` and
  `Device/ST/STM32N6xx/LICENSE.txt` files. CMSIS is Apache-2.0.
- **Camera middleware and ISP:** the source was taken from ST's
  [STM32N6 GettingStarted ImageClassification reference](https://github.com/STMicroelectronics/STM32N6-GettingStarted-ImageClassification/tree/420336424f05e1320ea46a5ec8ac6b1d23c8464e).
  See `firmware/Middlewares/Camera/LICENSE.md` and the ISP component notices.
  The middleware notice contains SLA0044 terms.
- **IMX335 sensor component:** see
  `firmware/Middlewares/Camera/sensors/imx335/LICENSE.md` and `LICENSE.txt`;
  preserve their BSD-3-Clause notices.
- **FSBL external-memory middleware:** see
  `firmware/FSBL/ExtMem/LICENSE.txt`; it contains SLA0044 terms.

`firmware/Middlewares/Camera/sensors/cmw_imx335.c` is a local modification of
the ST reference version. Keep its upstream notice and applicable component
terms. Do not apply the root MIT license to ST files or derivatives.

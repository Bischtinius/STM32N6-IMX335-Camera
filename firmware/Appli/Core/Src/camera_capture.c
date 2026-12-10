#include "camera_capture.h"

#include "cmw_camera.h"
#include "main.h"

#define PREVIEW_WIDTH 160U
#define PREVIEW_HEIGHT 120U
#define CAPTURE_TIMEOUT_MS 3000U

static uint8_t preview[PREVIEW_WIDTH * PREVIEW_HEIGHT * 2U] __attribute__((aligned(32)));
static uint8_t frame[CAMERA_FRAME_STRIDE * CAMERA_FRAME_HEIGHT] __attribute__((aligned(32)));
static volatile bool frame_ready;
static volatile bool frame_error;

HAL_StatusTypeDef MX_DCMIPP_ClockConfig(DCMIPP_HandleTypeDef *handle)
{
  (void)handle;
  RCC_PeriphCLKInitTypeDef clock = {0};
  /* FSBL configures PLL1 to 1200 MHz. CSI requires a 20 MHz reference. */
  clock.PeriphClockSelection = RCC_PERIPHCLK_DCMIPP;
  clock.DcmippClockSelection = RCC_DCMIPPCLKSOURCE_IC17;
  clock.ICSelection[RCC_IC17].ClockSelection = RCC_ICCLKSOURCE_PLL1;
  clock.ICSelection[RCC_IC17].ClockDivider = 4;
  if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return HAL_ERROR;
  clock.PeriphClockSelection = RCC_PERIPHCLK_CSI;
  clock.ICSelection[RCC_IC18].ClockSelection = RCC_ICCLKSOURCE_PLL1;
  clock.ICSelection[RCC_IC18].ClockDivider = 60;
  return HAL_RCCEx_PeriphCLKConfig(&clock);
}

bool camera_capture_init(void)
{
  RIMC_MasterConfig_t master = {0};
  master.MasterCID = RIF_CID_1;
  /* Non-privileged DCMIPP transactions left SRAM buffers untouched on this board. */
  master.SecPriv = RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_PRIV;
  HAL_RIF_RIMC_ConfigMasterAttributes(RIF_MASTER_INDEX_DCMIPP, &master);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_CSI,
                                        RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_DCMIPP,
                                        RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_I2C2,
                                        RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOA, GPIO_PIN_0, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOO, GPIO_PIN_5, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  CMW_CameraInit_t config = {.width = 0, .height = 0, .fps = 30,
                             .mirror_flip = CMW_MIRRORFLIP_NONE};
  if (CMW_CAMERA_Init(&config, NULL) != CMW_ERROR_NONE) return false;

  CMW_DCMIPP_Conf_t pipe = {0};
  uint32_t pitch = 0;
  pipe.output_width = PREVIEW_WIDTH;
  pipe.output_height = PREVIEW_HEIGHT;
  pipe.output_format = DCMIPP_PIXEL_PACKER_FORMAT_RGB565_1;
  pipe.output_bpp = 2;
  pipe.mode = CMW_Aspect_ratio_fullscreen;
  if (CMW_CAMERA_SetPipeConfig(DCMIPP_PIPE1, &pipe, &pitch) != CMW_ERROR_NONE ||
      pitch != PREVIEW_WIDTH * 2U) return false;

  pipe.output_width = CAMERA_FRAME_WIDTH;
  pipe.output_height = CAMERA_FRAME_HEIGHT;
  pipe.output_format = DCMIPP_PIXEL_PACKER_FORMAT_RGB888_YUV444_1;
  pipe.output_bpp = 3;
  /* Match the RGB byte order expected by preprocessing and the receiver. */
  pipe.enable_swap = 1;
  if (CMW_CAMERA_SetPipeConfig(DCMIPP_PIPE2, &pipe, &pitch) != CMW_ERROR_NONE ||
      pitch != CAMERA_FRAME_STRIDE) return false;

  return CMW_CAMERA_Start(DCMIPP_PIPE1, preview, CMW_MODE_CONTINUOUS) == CMW_ERROR_NONE;
}

bool camera_capture_poll(void)
{
  return CMW_CAMERA_Run() == CMW_ERROR_NONE && !frame_error;
}

const uint8_t *camera_capture_frame(void (*service)(void))
{
  frame_ready = false;
  frame_error = false;
  if (CMW_CAMERA_Start(DCMIPP_PIPE2, frame, CMW_MODE_SNAPSHOT) != CMW_ERROR_NONE)
    return NULL;
  uint32_t started = HAL_GetTick();
  while (!frame_ready && !frame_error && HAL_GetTick() - started < CAPTURE_TIMEOUT_MS)
  {
    if (service) service();
    if (!camera_capture_poll()) break;
  }
  if (!frame_ready || frame_error)
  {
    (void)HAL_DCMIPP_CSI_PIPE_Stop(CMW_CAMERA_GetDCMIPPHandle(), DCMIPP_PIPE2,
                                    DCMIPP_VIRTUAL_CHANNEL0);
    return NULL;
  }
  return frame;
}

int CMW_CAMERA_PIPE_FrameEventCallback(uint32_t pipe)
{
  if (pipe == DCMIPP_PIPE2) frame_ready = true;
  return CMW_ERROR_NONE;
}

void CMW_CAMERA_PIPE_ErrorCallback(uint32_t pipe)
{
  (void)pipe;
  frame_error = true;
}

void CSI_IRQHandler(void)
{
  HAL_DCMIPP_CSI_IRQHandler(CMW_CAMERA_GetDCMIPPHandle());
}

void DCMIPP_IRQHandler(void)
{
  HAL_DCMIPP_IRQHandler(CMW_CAMERA_GetDCMIPPHandle());
}

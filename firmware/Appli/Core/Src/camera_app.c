#include "camera_app.h"
#include "camera_capture.h"
#include "camera_preprocess.h"
#include "camera_transfer.h"
#include "main.h"

#define GREEN GPIO_PIN_0
#define BLUE GPIO_PIN_8
#define RED GPIO_PIN_10
#define ALL_LEDS (GREEN | BLUE | RED)
#define BUTTON GPIO_PIN_13
#define DEBOUNCE_MS 30U
#define TRANSFER_BLINK_MS 250U

static uint8_t output[CAMERA_IMAGE_BYTES];
static uint8_t workspace[CAMERA_FRAME_HEIGHT * CAMERA_IMAGE_SIDE * 3U];
static uint16_t histogram[3][256];
static uint32_t capture_id;
static uint32_t button_changed;
static uint32_t transfer_started;
static bool last_raw, stable, armed;

static void show(uint16_t lights)
{
  HAL_GPIO_WritePin(GPIOG, ALL_LEDS, GPIO_PIN_SET);
  if (lights) HAL_GPIO_WritePin(GPIOG, lights, GPIO_PIN_RESET);
}

static void indicate(uint16_t lights)
{
  for (unsigned i = 0; i < 2; ++i)
  {
    show(lights);
    HAL_Delay(250);
    show(0);
    HAL_Delay(250);
  }
}

static void service_transfer(void)
{
  if (!camera_capture_poll()) camera_app_fatal();
  bool blue = ((HAL_GetTick() - transfer_started) / TRANSFER_BLINK_MS) % 2U == 0U;
  HAL_GPIO_WritePin(GPIOG, BLUE, blue ? GPIO_PIN_RESET : GPIO_PIN_SET);
}

bool camera_app_init(void)
{
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_GPIOC_CLK_ENABLE();
  HAL_GPIO_ConfigPinAttributes(GPIOG, ALL_LEDS, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOC, BUTTON, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  HAL_GPIO_WritePin(GPIOG, ALL_LEDS, GPIO_PIN_SET);
  gpio.Pin = ALL_LEDS;
  gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_LOW;
  HAL_GPIO_Init(GPIOG, &gpio);
  gpio.Pin = BUTTON;
  gpio.Mode = GPIO_MODE_INPUT;
  gpio.Pull = GPIO_PULLDOWN;
  HAL_GPIO_Init(GPIOC, &gpio);
  show(BLUE);
  if (!camera_transfer_init() || !camera_capture_init()) return false;
  last_raw = HAL_GPIO_ReadPin(GPIOC, BUTTON) == GPIO_PIN_SET;
  stable = last_raw;
  armed = false;
  button_changed = HAL_GetTick();
  show(GREEN);
  return true;
}

void camera_app_fatal(void)
{
  for (;;) { show(RED); HAL_Delay(250); show(0); HAL_Delay(250); }
}

void camera_app_poll(void)
{
  if (!camera_capture_poll()) camera_app_fatal();
  bool raw = HAL_GPIO_ReadPin(GPIOC, BUTTON) == GPIO_PIN_SET;
  uint32_t now = HAL_GetTick();
  if (raw != last_raw) { last_raw = raw; button_changed = now; }
  if (now - button_changed < DEBOUNCE_MS) return;
  if (!raw) armed = true;
  if (raw == stable) return;
  stable = raw;
  if (!stable || !armed) return;
  armed = false;

  show(BLUE | GREEN);
  const uint8_t *frame = camera_capture_frame(NULL);
  if (!frame || !camera_preprocess(frame, CAMERA_FRAME_WIDTH, CAMERA_FRAME_HEIGHT,
                                    CAMERA_FRAME_STRIDE, workspace, sizeof(workspace), output))
  {
    indicate(RED);
  }
  else
  {
    camera_histogram(output, histogram);
    indicate(GREEN);
    show(GREEN);
    transfer_started = HAL_GetTick();
    bool sent = camera_transfer_send(++capture_id, output, histogram, service_transfer);
    if (!sent) indicate(BLUE | RED);
  }
  show(GREEN);
  /* No press held during the busy period may become a queued capture. */
  last_raw = stable = HAL_GPIO_ReadPin(GPIOC, BUTTON) == GPIO_PIN_SET;
  button_changed = HAL_GetTick();
  armed = false;
}

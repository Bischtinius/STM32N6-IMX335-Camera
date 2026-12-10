#include "main.h"
#include "camera_app.h"
#include "camera_capture.h"
#include "camera_transfer.h"
#include <assert.h>
#include <setjmp.h>
#include <string.h>

static uint32_t ticks, leds, button, transfer_end;
static bool transfer_success = true;
static unsigned transfers, failures;
static bool transfer_active, isp_failure, isp_failed;
static unsigned transfer_polls, service_returns, fatal_delays;
static jmp_buf fatal_exit;
static uint8_t frame[CAMERA_FRAME_BYTES];

uint32_t HAL_GetTick(void) { return ticks; }
void HAL_Delay(uint32_t delay)
{
  ticks += delay;
  if (isp_failed)
  {
    assert(delay == 250U);
    assert(leds == (fatal_delays % 2U == 0U ? GPIO_PIN_10 : 0U));
    if (++fatal_delays == 4U) longjmp(fatal_exit, 1);
  }
}
void HAL_GPIO_Init(void *port, GPIO_InitTypeDef *gpio) { (void)port; (void)gpio; }
void HAL_GPIO_ConfigPinAttributes(void *port, uint32_t pins, uint32_t flags)
{ (void)port; (void)pins; (void)flags; }
void HAL_GPIO_WritePin(void *port, uint32_t pins, uint32_t state)
{
  assert(port == GPIOG);
  if (state == GPIO_PIN_RESET) leds |= pins;
  else leds &= ~pins;
  if (leds == (GPIO_PIN_8 | GPIO_PIN_10)) ++failures;
}
uint32_t HAL_GPIO_ReadPin(void *port, uint32_t pin)
{ assert(port == GPIOC && pin == GPIO_PIN_13); return button; }
bool camera_capture_init(void) { return true; }
bool camera_capture_poll(void)
{
  if (transfer_active)
  {
    ++transfer_polls;
    if (isp_failure && transfer_polls == 3U)
    {
      isp_failed = true;
      return false;
    }
  }
  return true;
}
const uint8_t *camera_capture_frame(void (*service)(void))
{
  assert(service == NULL);
  return frame;
}
bool camera_transfer_init(void) { return true; }
bool camera_transfer_send(uint32_t id, const uint8_t image[CAMERA_FRAME_BYTES],
                          const uint32_t histogram[3][256], void (*service)(void))
{
  assert(image == frame);
  for (unsigned channel = 0; channel < 3U; ++channel)
    assert(histogram[channel][0] == CAMERA_FRAME_WIDTH * CAMERA_FRAME_HEIGHT);
  assert(id == ++transfers && service != NULL);
  transfer_active = true;
  uint32_t start = ticks;
  const unsigned offsets[] = {0, 249, 250, 499, 500, 750};
  for (unsigned i = 0; i < sizeof(offsets) / sizeof(offsets[0]); ++i)
  {
    ticks = start + offsets[i];
    service();
    ++service_returns;
    assert(transfer_polls == i + 1U);
    assert((leds & GPIO_PIN_0) != 0);
    assert((leds & GPIO_PIN_10) == 0);
    assert(((leds & GPIO_PIN_8) != 0) == ((offsets[i] / 250U) % 2U == 0));
  }
  transfer_end = ticks;
  transfer_active = false;
  return transfer_success;
}

int main(int argc, char **argv)
{
  if (argc > 1) transfer_success = strcmp(argv[1], "failure") != 0;
  if (argc > 1) isp_failure = strcmp(argv[1], "isp-failure") == 0;
  assert(camera_app_init());
  camera_app_poll();
  ticks += 31;
  camera_app_poll();
  button = GPIO_PIN_SET;
  camera_app_poll();
  ticks += 31;
  if (setjmp(fatal_exit) != 0)
  {
    assert(isp_failure && isp_failed && transfer_active);
    assert(transfers == 1U && transfer_polls == 3U && service_returns == 2U);
    assert(failures == 0U && fatal_delays == 4U);
    return 0;
  }
  camera_app_poll();
  assert(!isp_failure);
  assert(transfers == 1 && leds == GPIO_PIN_0);
  assert(transfer_polls == 6U && service_returns == 6U);
  assert(ticks - transfer_end == (transfer_success ? 0U : 1000U));
  assert(failures == (transfer_success ? 0U : 2U));
  camera_app_poll();
  assert(transfers == 1);
  return 0;
}

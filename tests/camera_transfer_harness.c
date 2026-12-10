#include "main.h"
#include "camera_transfer.h"
#include <stdio.h>
#include <string.h>

uint32_t test_uart_flags;
static unsigned transmitted;
static uint32_t ticks;
static unsigned services;
static unsigned ack_offset;
static uint32_t ack_wait;
typedef enum { NORMAL, DELAYED, MISSING, PARTIAL, REJECTED, UART_ERROR, NO_SERVICE } TestMode;
static TestMode mode;

uint32_t HAL_GetTick(void) { return ticks; }
static void service(void) { ++services; }
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *uart) { (void)uart; return HAL_OK; }
HAL_StatusTypeDef HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *clock) { (void)clock; return HAL_OK; }
void HAL_GPIO_Init(void *port, GPIO_InitTypeDef *gpio) { (void)port; (void)gpio; }
void HAL_GPIO_ConfigPinAttributes(void *port, uint32_t pins, uint32_t flags)
{ (void)port; (void)pins; (void)flags; }
void HAL_RIF_RISC_SetSlaveSecureAttributes(uint32_t peripheral, uint32_t flags)
{ (void)peripheral; (void)flags; }
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *uart, const uint8_t *data,
                                  uint16_t length, uint32_t timeout)
{
  (void)uart; (void)timeout;
  if (mode == UART_ERROR) return HAL_ERROR;
  transmitted += length;
  ticks += length / 6U + 1U;
  return fwrite(data, 1, length, stdout) == length ? HAL_OK : HAL_ERROR;
}
HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef *uart, uint8_t *data,
                                 uint16_t length, uint32_t timeout)
{
  (void)uart;
  if (transmitted < 25U + CAMERA_IMAGE_BYTES + 1536U) return HAL_TIMEOUT;
  if (length != 1) return HAL_ERROR;
  if (mode == MISSING || (mode == PARTIAL && ack_offset == 4U) ||
      (mode == DELAYED && ack_wait < 600U))
  {
    ticks += timeout;
    ack_wait += timeout;
    return HAL_TIMEOUT;
  }
  const uint8_t ack[9] = {'A', 'C', 'K', '1', 123, 0, 0, 0, mode == REJECTED ? 0 : 1};
  if (ack_offset >= sizeof(ack)) return HAL_ERROR;
  *data = ack[ack_offset++];
  return HAL_OK;
}

int main(int argc, char **argv)
{
  if (argc > 1)
  {
    if (strcmp(argv[1], "delayed") == 0) mode = DELAYED;
    else if (strcmp(argv[1], "missing") == 0) mode = MISSING;
    else if (strcmp(argv[1], "partial") == 0) mode = PARTIAL;
    else if (strcmp(argv[1], "rejected") == 0) mode = REJECTED;
    else if (strcmp(argv[1], "uart-error") == 0) mode = UART_ERROR;
    else if (strcmp(argv[1], "no-service") == 0) mode = NO_SERVICE;
    else if (strcmp(argv[1], "wrap") == 0) ticks = UINT32_MAX - 100U;
    else return 2;
  }
  static uint8_t image[CAMERA_IMAGE_BYTES];
  static uint16_t counts[3][256];
  for (unsigned i = 0; i < CAMERA_IMAGE_BYTES; ++i)
  {
    image[i] = (uint8_t)(i * 19U);
    ++counts[i % 3U][image[i]];
  }
  bool sent = camera_transfer_init() &&
      camera_transfer_send(123, image, counts, mode == NO_SERVICE ? NULL : service);
  if (mode != NO_SERVICE && mode != UART_ERROR && services < 100U) return 2;
  if (mode == NO_SERVICE && services != 0U) return 2;
  if (ack_wait > 4000U) return 2;
  return sent ? 0 : 1;
}

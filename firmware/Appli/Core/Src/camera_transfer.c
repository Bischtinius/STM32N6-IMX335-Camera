#include "camera_transfer.h"
#include "main.h"
#include <string.h>

#define UART_TRANSMIT_TIMEOUT_MS 30000U
#define UART_ACK_TIMEOUT_MS 4000U
#define UART_SERVICE_INTERVAL_MS 20U
#define UART_CHUNK_BYTES 128U

static UART_HandleTypeDef uart;
static uint8_t counts[3U * 256U * 4U];

static void put16(uint8_t *p, uint16_t value)
{
  p[0] = (uint8_t)value;
  p[1] = (uint8_t)(value >> 8);
}

static void put32(uint8_t *p, uint32_t value)
{
  for (unsigned i = 0; i < 4; ++i) p[i] = (uint8_t)(value >> (8U * i));
}

static uint32_t crc_update(uint32_t crc, const uint8_t *data, size_t size)
{
  while (size-- != 0U)
  {
    crc ^= *data++;
    for (unsigned bit = 0; bit < 8U; ++bit)
      crc = (crc >> 1) ^ (0xEDB88320U & (0U - (crc & 1U)));
  }
  return crc;
}

bool camera_transfer_init(void)
{
  GPIO_InitTypeDef gpio = {0};
  RCC_PeriphCLKInitTypeDef clock = {0};
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_LPUART1_CLK_ENABLE();
  HAL_RIF_RISC_SetSlaveSecureAttributes(RIF_RISC_PERIPH_INDEX_LPUART1,
                                        RIF_ATTRIBUTE_SEC | RIF_ATTRIBUTE_NPRIV);
  HAL_GPIO_ConfigPinAttributes(GPIOE, GPIO_PIN_5 | GPIO_PIN_6, GPIO_PIN_SEC | GPIO_PIN_NPRIV);
  gpio.Pin = GPIO_PIN_5 | GPIO_PIN_6;
  gpio.Mode = GPIO_MODE_AF_PP;
  gpio.Pull = GPIO_NOPULL;
  gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  gpio.Alternate = GPIO_AF3_LPUART1;
  HAL_GPIO_Init(GPIOE, &gpio);
  clock.PeriphClockSelection = RCC_PERIPHCLK_LPUART1;
  clock.Lpuart1ClockSelection = RCC_LPUART1CLKSOURCE_HSI;
  if (HAL_RCCEx_PeriphCLKConfig(&clock) != HAL_OK) return false;
  uart.Instance = LPUART1;
  uart.Init.BaudRate = 115200;
  uart.Init.WordLength = UART_WORDLENGTH_8B;
  uart.Init.StopBits = UART_STOPBITS_1;
  uart.Init.Parity = UART_PARITY_NONE;
  uart.Init.Mode = UART_MODE_TX_RX;
  uart.Init.HwFlowCtl = UART_HWCONTROL_NONE;
  uart.Init.OneBitSampling = UART_ONE_BIT_SAMPLE_DISABLE;
  uart.Init.ClockPrescaler = UART_PRESCALER_DIV1;
  uart.AdvancedInit.AdvFeatureInit = UART_ADVFEATURE_NO_INIT;
  return HAL_UART_Init(&uart) == HAL_OK;
}

static bool transmit(const uint8_t *data, size_t size, void (*service)(void))
{
  uint32_t started = HAL_GetTick();
  while (size != 0U)
  {
    if (service) service();
    uint32_t elapsed = HAL_GetTick() - started;
    if (elapsed >= UART_TRANSMIT_TIMEOUT_MS) return false;
    uint16_t chunk = size > UART_CHUNK_BYTES ? UART_CHUNK_BYTES : (uint16_t)size;
    if (HAL_UART_Transmit(&uart, data, chunk, UART_TRANSMIT_TIMEOUT_MS - elapsed) != HAL_OK)
      return false;
    data += chunk;
    size -= chunk;
  }
  return true;
}

static bool receive_ack(uint8_t ack[9], void (*service)(void))
{
  uint32_t started = HAL_GetTick();
  size_t received = 0;
  while (received < 9U)
  {
    if (service) service();
    uint32_t elapsed = HAL_GetTick() - started;
    if (elapsed >= UART_ACK_TIMEOUT_MS) return false;
    uint32_t timeout = UART_ACK_TIMEOUT_MS - elapsed;
    if (timeout > UART_SERVICE_INTERVAL_MS) timeout = UART_SERVICE_INTERVAL_MS;
    HAL_StatusTypeDef status = HAL_UART_Receive(&uart, &ack[received], 1, timeout);
    if (status == HAL_OK) ++received;
    else if (status != HAL_TIMEOUT) return false;
  }
  return true;
}

bool camera_transfer_send(uint32_t id, const uint8_t image[CAMERA_FRAME_BYTES],
                          const uint32_t histogram[3][256], void (*service)(void))
{
  uint8_t header[25] = {'C', 'A', 'M', '2'};
  uint8_t ack[9];
  uint8_t discarded;
  for (unsigned i = 0; i < 32U; ++i)
    if (HAL_UART_Receive(&uart, &discarded, 1, 0) != HAL_OK) break;
  __HAL_UART_CLEAR_OREFLAG(&uart);
  __HAL_UART_CLEAR_FEFLAG(&uart);
  __HAL_UART_CLEAR_NEFLAG(&uart);
  for (unsigned channel = 0; channel < 3; ++channel)
    for (unsigned bin = 0; bin < 256; ++bin)
      put32(&counts[(channel * 256U + bin) * 4U], histogram[channel][bin]);
  uint32_t crc = crc_update(0xffffffffU, image, CAMERA_FRAME_BYTES);
  crc = crc_update(crc, counts, sizeof(counts)) ^ 0xffffffffU;
  put32(&header[4], id);
  put16(&header[8], CAMERA_FRAME_WIDTH);
  put16(&header[10], CAMERA_FRAME_HEIGHT);
  header[12] = 1;
  put32(&header[13], CAMERA_FRAME_BYTES);
  put32(&header[17], sizeof(counts));
  put32(&header[21], crc);
  if (!transmit(header, sizeof(header), service) ||
      !transmit(image, CAMERA_FRAME_BYTES, service) ||
      !transmit(counts, sizeof(counts), service) || !receive_ack(ack, service))
    return false;
  uint8_t expected[9] = {'A', 'C', 'K', '2', 0, 0, 0, 0, 1};
  put32(&expected[4], id);
  return memcmp(ack, expected, sizeof(ack)) == 0;
}

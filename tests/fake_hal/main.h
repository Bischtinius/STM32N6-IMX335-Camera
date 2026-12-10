#ifndef TEST_MAIN_H
#define TEST_MAIN_H
#include <stdint.h>
#include <stddef.h>
typedef enum { HAL_OK, HAL_ERROR, HAL_TIMEOUT, HAL_BUSY } HAL_StatusTypeDef;
typedef struct { uint32_t Pin, Mode, Pull, Speed, Alternate; } GPIO_InitTypeDef;
typedef struct { uint32_t PeriphClockSelection, Lpuart1ClockSelection; } RCC_PeriphCLKInitTypeDef;
typedef struct {
  void *Instance;
  struct { uint32_t BaudRate, WordLength, StopBits, Parity, Mode, HwFlowCtl, OneBitSampling, ClockPrescaler; } Init;
  struct { uint32_t AdvFeatureInit; } AdvancedInit;
} UART_HandleTypeDef;
#define GPIOE ((void *)1)
#define GPIOG ((void *)3)
#define GPIOC ((void *)4)
#define LPUART1 ((void *)2)
#define GPIO_PIN_0 1U
#define GPIO_PIN_5 1U
#define GPIO_PIN_6 2U
#define GPIO_PIN_8 256U
#define GPIO_PIN_10 1024U
#define GPIO_PIN_13 8192U
#define GPIO_PIN_SET 1U
#define GPIO_PIN_RESET 0U
#define GPIO_PIN_SEC 1U
#define GPIO_PIN_NPRIV 2U
#define GPIO_MODE_AF_PP 0U
#define GPIO_MODE_OUTPUT_PP 1U
#define GPIO_MODE_INPUT 2U
#define GPIO_PULLDOWN 1U
#define GPIO_NOPULL 0U
#define GPIO_SPEED_FREQ_HIGH 0U
#define GPIO_SPEED_FREQ_LOW 1U
#define GPIO_AF3_LPUART1 0U
#define RIF_RISC_PERIPH_INDEX_LPUART1 0U
#define RIF_ATTRIBUTE_SEC 1U
#define RIF_ATTRIBUTE_NPRIV 2U
#define RCC_PERIPHCLK_LPUART1 0U
#define RCC_LPUART1CLKSOURCE_HSI 0U
#define UART_WORDLENGTH_8B 0U
#define UART_STOPBITS_1 0U
#define UART_PARITY_NONE 0U
#define UART_MODE_TX_RX 0U
#define UART_HWCONTROL_NONE 0U
#define UART_ONE_BIT_SAMPLE_DISABLE 0U
#define UART_PRESCALER_DIV1 0U
#define UART_ADVFEATURE_NO_INIT 0U
#define UART_FLAG_ORE 1U
#define UART_FLAG_FE 2U
#define UART_FLAG_NE 4U
#define __HAL_RCC_GPIOE_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOG_CLK_ENABLE() ((void)0)
#define __HAL_RCC_GPIOC_CLK_ENABLE() ((void)0)
#define __HAL_RCC_LPUART1_CLK_ENABLE() ((void)0)
extern uint32_t test_uart_flags;
#define __HAL_UART_GET_FLAG(u, f) (test_uart_flags & (f))
#define __HAL_UART_CLEAR_OREFLAG(u) (test_uart_flags &= ~UART_FLAG_ORE)
#define __HAL_UART_CLEAR_FEFLAG(u) (test_uart_flags &= ~UART_FLAG_FE)
#define __HAL_UART_CLEAR_NEFLAG(u) (test_uart_flags &= ~UART_FLAG_NE)
uint32_t HAL_GetTick(void);
void HAL_Delay(uint32_t);
uint32_t HAL_GPIO_ReadPin(void *, uint32_t);
HAL_StatusTypeDef HAL_UART_Transmit(UART_HandleTypeDef *, const uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_UART_Receive(UART_HandleTypeDef *, uint8_t *, uint16_t, uint32_t);
HAL_StatusTypeDef HAL_UART_Init(UART_HandleTypeDef *);
HAL_StatusTypeDef HAL_RCCEx_PeriphCLKConfig(RCC_PeriphCLKInitTypeDef *);
void HAL_GPIO_Init(void *, GPIO_InitTypeDef *);
void HAL_GPIO_WritePin(void *, uint32_t, uint32_t);
void HAL_GPIO_ConfigPinAttributes(void *, uint32_t, uint32_t);
void HAL_RIF_RISC_SetSlaveSecureAttributes(uint32_t, uint32_t);
#endif

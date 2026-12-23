// /**
//   ******************************************************************************
//   * @file    UART/UART_TwoBoards_ComPolling/Inc/main.h 
//   * @author  MCD Application Team
//   * @brief   Header for main.c module
//   ******************************************************************************
//   * @attention
//   *
//   * Copyright (c) 2017 STMicroelectronics.
//   * All rights reserved.
//   *
//   * This software is licensed under terms that can be found in the LICENSE file
//   * in the root directory of this software component.
//   * If no LICENSE file comes with this software, it is provided AS-IS.
//   *
//   ******************************************************************************
//   */

// /* Define to prevent recursive inclusion -------------------------------------*/
// #ifndef __MAIN_H
// #define __MAIN_H

// /* Includes ------------------------------------------------------------------*/
// #include "stm32l4xx_hal.h"
// #include "stm32l4xx_nucleo.h"
// /* Exported types ------------------------------------------------------------*/
// /* Exported constants --------------------------------------------------------*/
// /* User can use this section to tailor USARTx/UARTx instance used and associated 
//    resources */
// /* Definition for USARTx clock resources */
// #define USARTx                           UART4
// #define USARTx_CLK_ENABLE()              __HAL_RCC_UART4_CLK_ENABLE()
// #define USARTx_RX_GPIO_CLK_ENABLE()      __HAL_RCC_GPIOC_CLK_ENABLE()
// #define USARTx_TX_GPIO_CLK_ENABLE()      __HAL_RCC_GPIOC_CLK_ENABLE()

// #define USARTx_FORCE_RESET()             __HAL_RCC_UART4_FORCE_RESET()
// #define USARTx_RELEASE_RESET()           __HAL_RCC_UART4_RELEASE_RESET()

// /* Definition for USARTx Pins */
// #define USARTx_TX_PIN                    GPIO_PIN_10
// #define USARTx_TX_GPIO_PORT              GPIOC
// #define USARTx_TX_AF                     GPIO_AF8_UART4
// #define USARTx_RX_PIN                    GPIO_PIN_11
// #define USARTx_RX_GPIO_PORT              GPIOC
// #define USARTx_RX_AF                     GPIO_AF8_UART4

// /* Size of Transmission buffer */
// #define TXBUFFERSIZE                      (COUNTOF(aTxBuffer) - 1)
// /* Size of Reception buffer */
// #define RXBUFFERSIZE                      TXBUFFERSIZE
  
// /* Exported macro ------------------------------------------------------------*/
// #define COUNTOF(__BUFFER__)   (sizeof(__BUFFER__) / sizeof(*(__BUFFER__)))
// /* Exported functions ------------------------------------------------------- */

// #endif /* __MAIN_H */

#ifndef __MAIN_H
#define __MAIN_H

#ifdef __cplusplus
extern "C" {
#endif

#include "stm32l4xx_hal.h"

/* LED2 on NUCLEO-L452RE (PA5) */
#define LED2_PIN         GPIO_PIN_5
#define LED2_GPIO_PORT   GPIOA
#define LED2_GPIO_CLK_ENABLE()  __HAL_RCC_GPIOA_CLK_ENABLE()

/* User button B1 on NUCLEO-L452RE (PC13, active low) */
#define USER_BUTTON_PIN        GPIO_PIN_13
#define USER_BUTTON_GPIO_PORT  GPIOC
#define USER_BUTTON_GPIO_CLK_ENABLE() __HAL_RCC_GPIOC_CLK_ENABLE()

void Error_Handler(void);

#ifdef __cplusplus
}
#endif

#endif /* __MAIN_H */
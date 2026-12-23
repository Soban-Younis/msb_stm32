#ifndef BOOT_UART_H
#define BOOT_UART_H

#include <stdint.h>
#include "boot_config.h"
#include "boot_state.h"
#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize USART2 (PA2 TX, PA3 RX) at 115200 8N1 */
void boot_uart_init(void);

/* Return the underlying HAL UART handle (used by ChronoLog) */
UART_HandleTypeDef *boot_uart_handle(void);

/* Read a single byte with timeout in milliseconds.
 * Returns 1 if a byte was received, 0 on timeout, -1 on error. */
int boot_uart_read_byte(uint8_t *out_byte, uint32_t timeout_ms);

/* Blocking write of a buffer */
void boot_uart_write(const uint8_t *data, uint16_t len);

/* Wait until last TX completes (or short bounded timeout) */
void boot_uart_flush(void);

/* Return 1 if user button (PC13) is held low at startup */
int boot_uart_button_pressed(void);

/* Return HAL-backed UART ops table for boot_state */
BootUartOps boot_uart_ops(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_UART_H */
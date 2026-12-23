#ifndef BOOT_LOG_H
#define BOOT_LOG_H

#include <stdint.h>
#include "boot_config.h"
#include "boot_state.h"
#include "main.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize ChronoLog and bind it to the bootloader UART handle */
void boot_log_init(void);

/* Return HAL-backed logging ops table for boot_state */
BootLogOps boot_log_ops(void);

/* Suppress/un-suppress log TX (used during active binary protocol transfer) */
void boot_log_set_suppressed(int suppressed);

/* Direct logging API (variadic) */
void boot_log_info(const char *fmt, ...);
void boot_log_warn(const char *fmt, ...);
void boot_log_error(const char *fmt, ...);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_LOG_H */
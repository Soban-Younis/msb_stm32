#include "boot_log.h"
#include "boot_uart.h"
#include "ChronoLog.h"
#include <cstdarg>
#include <cstdio>

/* ChronoLog instance for bootloader */
static ChronoLogger g_boot_logger("BOOT", CHRONOLOG_LEVEL_DEBUG);

/* Suppression flag: when 1, all log output is dropped so binary protocol
 * frames on USART2 are never interleaved with ASCII log lines. */
static volatile int g_log_suppressed = 0;

extern "C" void boot_log_init(void)
{
#if defined(CHRONOLOG_PLATFORM_STM32_HAL)
    g_boot_logger.setUartHandler(boot_uart_handle());
#endif
    g_log_suppressed = 0;
    g_boot_logger.setLevel(CHRONOLOG_LEVEL_DEBUG);
}

extern "C" void boot_log_set_suppressed(int suppressed)
{
    g_log_suppressed = suppressed ? 1 : 0;
}

static void vlog_formatted(ChronoLogLevel level, const char *fmt, va_list ap)
{
    if (g_log_suppressed) {
        return;
    }

    char buf[128];
    vsnprintf(buf, sizeof(buf), fmt, ap);

    if (level == CHRONOLOG_LEVEL_ERROR) {
        g_boot_logger.error("%s", buf);
    } else if (level == CHRONOLOG_LEVEL_WARN) {
        g_boot_logger.warn("%s", buf);
    } else if (level == CHRONOLOG_LEVEL_INFO) {
        g_boot_logger.info("%s", buf);
    } else {
        g_boot_logger.debug("%s", buf);
    }
}

extern "C" void boot_log_info(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_INFO, fmt, ap);
    va_end(ap);
}

extern "C" void boot_log_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_WARN, fmt, ap);
    va_end(ap);
}

extern "C" void boot_log_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_ERROR, fmt, ap);
    va_end(ap);
}

/* Adapter functions for the BootLogOps struct used by boot_state.c */
static void ops_info(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_INFO, fmt, ap);
    va_end(ap);
}

static void ops_warn(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_WARN, fmt, ap);
    va_end(ap);
}

static void ops_error(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    vlog_formatted(CHRONOLOG_LEVEL_ERROR, fmt, ap);
    va_end(ap);
}

static void ops_set_suppressed(int suppressed)
{
    boot_log_set_suppressed(suppressed);
}

extern "C" BootLogOps boot_log_ops(void)
{
    BootLogOps ops;
    ops.log_info       = ops_info;
    ops.log_warn       = ops_warn;
    ops.log_error      = ops_error;
    ops.set_suppressed = ops_set_suppressed;
    return ops;
}
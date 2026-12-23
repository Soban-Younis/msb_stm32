#ifndef BOOT_STATE_H
#define BOOT_STATE_H

#include <stdint.h>
#include <stddef.h>
#include "boot_config.h"
#include "boot_protocol.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef enum {
    BOOT_ST_IDLE = 0,
    BOOT_ST_WAIT_UART,
    BOOT_ST_DOWNLOAD,
    BOOT_ST_JUMPING,
    BOOT_ST_REBOOTING
} BootStateId;

typedef struct {
    int  (*flash_erase_slot)(uint8_t slot);
    int  (*flash_write)(uint32_t abs_addr, const uint8_t *data, uint32_t len);
    uint32_t (*flash_crc_slot)(uint8_t slot, uint32_t size);
    int  (*flash_is_app_valid)(uint8_t slot);
    int  (*flash_flush)(void);   /* NEW */
} BootFlashOps;

typedef struct {
    int  (*send_frame)(uint8_t cmd, uint8_t seq, const uint8_t *payload, uint16_t len);
    void (*flush)(void);
} BootUartOps;

typedef struct {
    void (*log_info)(const char *fmt, ...);
    void (*log_warn)(const char *fmt, ...);
    void (*log_error)(const char *fmt, ...);
    void (*set_suppressed)(int suppressed);
} BootLogOps;

typedef struct {
    BootStateId state;

    /* Injected ops */
    BootFlashOps flash;
    BootUartOps  uart;
    BootLogOps   log;

    /* Frame receive parser */
    BootFrameParser parser;

    /* Boot window management */
    uint32_t boot_window_start_ms;
    uint32_t last_activity_ms;
    int      force_wait_forever;
    int      window_expired;

    /* Active download context */
    uint8_t  dl_slot;
    uint32_t dl_total_size;
    uint32_t dl_expected_crc;
    uint32_t dl_bytes_received;
    uint32_t dl_running_crc;    /* CRC32 over received payload */
    uint8_t  dl_has_data;
    uint8_t  dl_offset_accum[8];
    uint8_t  dl_offset_accum_len;

    /* Pending control actions */
    int      jump_requested;
    uint8_t  jump_slot;
    int      reboot_requested;
} BootState;


void boot_state_init(BootState *st,
                     const BootFlashOps *flash,
                     const BootUartOps *uart,
                     const BootLogOps *log);

/* Feed one received UART byte into protocol parser + state machine */
void boot_state_feed_byte(BootState *st, uint8_t byte, uint32_t now_ms);

/* Periodic tick for timeouts and boot-window expiry */
void boot_state_tick(BootState *st, uint32_t now_ms);

/* Manual override: stay in WAIT_UART indefinitely (button held) */
void boot_state_force_wait(BootState *st);

int     boot_state_should_jump(const BootState *st);
uint8_t boot_state_jump_slot(const BootState *st);
int     boot_state_should_reboot(const BootState *st);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_STATE_H */
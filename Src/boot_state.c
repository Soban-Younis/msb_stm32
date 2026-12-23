#include "boot_state.h"
#include <string.h>

/* -------------------------------------------------------------------------- */
/* Helpers                                                                    */
/* -------------------------------------------------------------------------- */

static void send_ack(BootState *st, uint8_t seq, const uint8_t *payload, uint16_t len)
{
    st->uart.send_frame(BOOT_RSP_ACK, seq, payload, len);
}

static void send_nak(BootState *st, uint8_t seq, uint8_t err)
{
    st->uart.send_frame(BOOT_RSP_NAK, seq, &err, 1);
}

static void reset_download(BootState *st)
{
    st->dl_slot             = SLOT_NONE;
    st->dl_total_size       = 0;
    st->dl_expected_crc     = 0;
    st->dl_bytes_received   = 0;
    st->dl_running_crc      = 0xFFFFFFFFUL;
    st->dl_has_data         = 0;
    st->dl_offset_accum_len = 0;
}

static void enter_state(BootState *st, BootStateId next)
{
    if (st->state == BOOT_ST_DOWNLOAD && next != BOOT_ST_DOWNLOAD) {
        st->log.set_suppressed(0);
        st->log.log_info("BOOT: leaving DOWNLOAD state");
    }
    if (next == BOOT_ST_DOWNLOAD && st->state != BOOT_ST_DOWNLOAD) {
        st->log.set_suppressed(1);
    }
    st->state = next;
}

/* -------------------------------------------------------------------------- */
/* Command handlers                                                           */
/* -------------------------------------------------------------------------- */

static void handle_ping(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)pl;
    if (len != 0) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    send_ack(st, seq, NULL, 0);
}

static void handle_info(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)pl;
    if (len != 0) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }

    uint8_t info[16];
    info[0] = BOOT_PROTO_VER_MAJOR;
    info[1] = BOOT_PROTO_VER_MINOR;
    info[2] = BOOT_VERSION_MAJOR;
    info[3] = BOOT_VERSION_MINOR;
    info[4] = BOOT_VERSION_PATCH;
    info[5] = SLOT_A; /* Phase 1: active slot is A */
    uint32_t sa = st->flash.flash_is_app_valid(SLOT_A) ? SLOT_A_SIZE : 0U;
    uint32_t sb = 0U;
    memcpy(&info[6],  &sa, 4);
    memcpy(&info[10], &sb, 4);
    uint16_t mp = BOOT_MAX_PAYLOAD;
    memcpy(&info[14], &mp, 2);
    send_ack(st, seq, info, sizeof(info));
}

static void handle_begin_download(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    if (len != 9) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    if (st->state == BOOT_ST_DOWNLOAD) { send_nak(st, seq, BOOT_ERR_BAD_STATE); return; }

    uint8_t slot = pl[0];
    uint32_t size, crc;
    memcpy(&size, &pl[1], 4);
    memcpy(&crc,  &pl[5], 4);

    if (!boot_slot_is_valid(slot)) { send_nak(st, seq, BOOT_ERR_BAD_ADDRESS); return; }
    if (size == 0 || size > boot_slot_size(slot)) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }

    st->log.log_info("BOOT: BEGIN_DOWNLOAD slot=%u size=%lu crc=0x%08lX",
                     (unsigned)slot, (unsigned long)size, (unsigned long)crc);

    reset_download(st);
    st->dl_slot         = slot;
    st->dl_total_size   = size;
    st->dl_expected_crc = crc;

    if (st->flash.flash_erase_slot(slot) != 0) {
        send_nak(st, seq, BOOT_ERR_FLASH_ERASE);
        reset_download(st);
        return;
    }

    enter_state(st, BOOT_ST_DOWNLOAD);
    send_ack(st, seq, NULL, 0);
}

static void handle_data(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    if (st->state != BOOT_ST_DOWNLOAD) { send_nak(st, seq, BOOT_ERR_BAD_STATE); return; }
    if (len < 5) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }

    uint32_t offset;
    memcpy(&offset, pl, 4);
    uint16_t chunk_len = len - 4;
    const uint8_t *chunk = pl + 4;

    if (offset > st->dl_total_size || (offset + chunk_len) > st->dl_total_size) {
        send_nak(st, seq, BOOT_ERR_BAD_ADDRESS);
        return;
    }

    uint32_t abs_addr = boot_slot_base(st->dl_slot) + offset;
    if (st->flash.flash_write(abs_addr, chunk, chunk_len) != 0) {
        send_nak(st, seq, BOOT_ERR_FLASH_WRITE);
        return;
    }

    st->dl_bytes_received += chunk_len;
    st->dl_running_crc = boot_crc32_update(st->dl_running_crc, chunk, chunk_len);
    st->dl_has_data = 1;

    send_ack(st, seq, NULL, 0);
}

static void handle_end_download(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)pl;
    if (len != 0) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    if (st->state != BOOT_ST_DOWNLOAD) { send_nak(st, seq, BOOT_ERR_BAD_STATE); return; }

    st->log.set_suppressed(0);

    st->log.log_info("BOOT: END_DOWNLOAD received bytes=%lu/%lu",
                     (unsigned long)st->dl_bytes_received,
                     (unsigned long)st->dl_total_size);

    if (st->dl_bytes_received != st->dl_total_size) {
        st->log.log_error("BOOT: END_DOWNLOAD size mismatch");
        send_nak(st, seq, BOOT_ERR_VERIFY);
        enter_state(st, BOOT_ST_WAIT_UART);
        reset_download(st);
        return;
    }

    uint32_t computed = st->flash.flash_crc_slot(st->dl_slot, st->dl_total_size);
    st->log.log_info("BOOT: END_DOWNLOAD computed=0x%08lX expected=0x%08lX",
                     (unsigned long)computed, (unsigned long)st->dl_expected_crc);
    if (computed != st->dl_expected_crc) {
        send_nak(st, seq, BOOT_ERR_VERIFY);
        enter_state(st, BOOT_ST_WAIT_UART);
        reset_download(st);
        return;
    }

    st->log.log_info("BOOT: image verified crc=0x%08lX", (unsigned long)computed);
    enter_state(st, BOOT_ST_WAIT_UART);
    send_ack(st, seq, NULL, 0);
    reset_download(st);
}

static void handle_abort(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)pl;
    if (len != 0) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    reset_download(st);
    enter_state(st, BOOT_ST_WAIT_UART);
    send_ack(st, seq, NULL, 0);
}

static void handle_jump(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    if (len != 1) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    uint8_t slot = pl[0];
    if (slot == SLOT_ACTIVE) slot = SLOT_A;
    if (!boot_slot_is_valid(slot)) { send_nak(st, seq, BOOT_ERR_BAD_ADDRESS); return; }
    if (!st->flash.flash_is_app_valid(slot)) { send_nak(st, seq, BOOT_ERR_NO_IMAGE); return; }

    send_ack(st, seq, NULL, 0);
    st->jump_requested = 1;
    st->jump_slot = slot;
    enter_state(st, BOOT_ST_JUMPING);
}

static void handle_reboot(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    (void)pl;
    if (len != 0) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    send_ack(st, seq, NULL, 0);
    st->reboot_requested = 1;
    enter_state(st, BOOT_ST_REBOOTING);
}

static void handle_erase_slot(BootState *st, uint8_t seq, const uint8_t *pl, uint16_t len)
{
    if (len != 1) { send_nak(st, seq, BOOT_ERR_BAD_LENGTH); return; }
    uint8_t slot = pl[0];
    if (!boot_slot_is_valid(slot)) { send_nak(st, seq, BOOT_ERR_BAD_ADDRESS); return; }
    if (st->state == BOOT_ST_DOWNLOAD) { send_nak(st, seq, BOOT_ERR_BAD_STATE); return; }
    if (st->flash.flash_erase_slot(slot) != 0) {
        send_nak(st, seq, BOOT_ERR_FLASH_ERASE);
        return;
    }
    send_ack(st, seq, NULL, 0);
}

static void dispatch_frame(BootState *st, const BootFrame *f, uint32_t now_ms)
{
    st->last_activity_ms = now_ms;

    /* If we're in WAIT_UART during boot window and get a valid frame,
     * extend the window so host can continue talking. */
    if (st->state == BOOT_ST_WAIT_UART && !st->window_expired) {
        st->boot_window_start_ms = now_ms;
    }

    switch (f->cmd) {
        case BOOT_CMD_PING:           handle_ping(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_INFO:           handle_info(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_BEGIN_DOWNLOAD: handle_begin_download(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_DATA:           handle_data(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_END_DOWNLOAD:   handle_end_download(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_ABORT:          handle_abort(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_JUMP_TO_APP:    handle_jump(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_REBOOT:         handle_reboot(st, f->seq, f->payload, f->len); break;
        case BOOT_CMD_ERASE_SLOT:     handle_erase_slot(st, f->seq, f->payload, f->len); break;
        default:                      send_nak(st, f->seq, BOOT_ERR_UNKNOWN_CMD); break;
    }
}

/* -------------------------------------------------------------------------- */
/* Public API                                                                 */
/* -------------------------------------------------------------------------- */

void boot_state_init(BootState *st,
                     const BootFlashOps *flash,
                     const BootUartOps *uart,
                     const BootLogOps *log)
{
    memset(st, 0, sizeof(*st));
    st->state = BOOT_ST_WAIT_UART;
    st->flash = *flash;
    st->uart  = *uart;
    st->log   = *log;
    boot_parser_init(&st->parser);
    reset_download(st);
    st->dl_running_crc = 0xFFFFFFFFUL;
}

void boot_state_force_wait(BootState *st)
{
    st->force_wait_forever = 1;
    enter_state(st, BOOT_ST_WAIT_UART);
}

void boot_state_feed_byte(BootState *st, uint8_t byte, uint32_t now_ms)
{
    BootFrame frame;
    int rc = boot_parser_feed_byte(&st->parser, byte, &frame, now_ms);
    if (rc == 1) {
        dispatch_frame(st, &frame, now_ms);
    }
    /* Do not send NAK on parse errors (rc < 0):
     * - stray bytes / partial frames from host get silently resynced
     * - host retries on ACK timeout anyway
     * - avoids blocking RX with TX on every noise byte */
}

void boot_state_tick(BootState *st, uint32_t now_ms)
{
    if (st->state == BOOT_ST_DOWNLOAD) {
        if ((now_ms - st->last_activity_ms) > BOOT_INACTIVITY_MS) {
            st->log.log_warn("BOOT: download timeout, aborting");
            st->log.set_suppressed(0);
            reset_download(st);
            enter_state(st, BOOT_ST_WAIT_UART);
        }
        return;
    }

    if (st->state == BOOT_ST_WAIT_UART && !st->force_wait_forever && !st->window_expired) {
        if ((now_ms - st->boot_window_start_ms) > BOOT_BOOT_WINDOW_MS) {
            st->window_expired = 1;
            if (st->flash.flash_is_app_valid(SLOT_A)) {
                st->jump_requested = 1;
                st->jump_slot = SLOT_A;
                enter_state(st, BOOT_ST_JUMPING);
            } else {
                st->log.log_warn("BOOT: no valid app, staying in bootloader");
            }
        }
    }
}

int boot_state_should_jump(const BootState *st)
{
    return st->jump_requested;
}

uint8_t boot_state_jump_slot(const BootState *st)
{
    return st->jump_slot;
}

int boot_state_should_reboot(const BootState *st)
{
    return st->reboot_requested;
}
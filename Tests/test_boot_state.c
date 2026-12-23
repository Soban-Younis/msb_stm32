#include "unity.h"
#include "boot_state.h"
#include "boot_protocol.h"
#include "boot_config.h"
#include <string.h>

/* --------------------------- Mock hardware state -------------------------- */

typedef struct {
    uint8_t  flash[SLOT_A_SIZE];
    int      erase_count[2];
    int      write_fail;
    int      erase_fail;
    uint8_t  is_valid[2];
} MockFlash;

static MockFlash mock_flash;

/* Mock flash ops */
static int mock_flash_erase_slot(uint8_t slot)
{
    if (mock_flash.erase_fail) return -1;
    if (!boot_slot_is_valid(slot)) return -1;
    mock_flash.erase_count[slot]++;
    memset(mock_flash.flash, 0xFF, sizeof(mock_flash.flash));
    mock_flash.is_valid[slot] = 0;
    return 0;
}

static int mock_flash_write(uint32_t abs_addr, const uint8_t *data, uint32_t len)
{
    if (mock_flash.write_fail) return -1;
    if (abs_addr < SLOT_A_ADDR || abs_addr + len > SLOT_A_ADDR + SLOT_A_SIZE) {
        return -1;
    }
    uint32_t offset = abs_addr - SLOT_A_ADDR;
    memcpy(&mock_flash.flash[offset], data, len);
    return 0;
}

static uint32_t mock_flash_crc_slot(uint8_t slot, uint32_t size)
{
    (void)slot;
    uint32_t crc = 0xFFFFFFFFUL;
    crc = boot_crc32_update(crc, mock_flash.flash, size);
    return boot_crc32_final(crc);
}

static int mock_flash_is_app_valid(uint8_t slot)
{
    if (!boot_slot_is_valid(slot)) return 0;
    return mock_flash.is_valid[slot];
}

static int mock_flash_flush(void) { return 0; }

/* ----------------------------- Mock UART ops ------------------------------ */

typedef struct {
    uint8_t  frame_buf[BOOT_FRAME_MAX_SIZE];
    uint16_t frame_len;
    int      sent_count;
    int      last_cmd;
    uint8_t  last_seq;
    uint8_t  last_err;
    int      flush_count;
} MockUart;

static MockUart mock_uart;

static int mock_uart_send_frame(uint8_t cmd, uint8_t seq,
                                const uint8_t *payload, uint16_t len)
{
    mock_uart.sent_count++;
    mock_uart.last_cmd = cmd;
    mock_uart.last_seq = seq;
    if (cmd == BOOT_RSP_NAK && payload && len >= 1) {
        mock_uart.last_err = payload[0];
    } else {
        mock_uart.last_err = 0;
    }
    mock_uart.frame_len = boot_frame_encode(cmd, seq, payload, len,
                                            mock_uart.frame_buf,
                                            sizeof(mock_uart.frame_buf));
    return 0;
}

static void mock_uart_flush(void)
{
    mock_uart.flush_count++;
}

/* ----------------------------- Mock log ops ------------------------------- */

static int mock_log_suppressed = 0;
static int mock_log_info_count = 0;
static int mock_log_warn_count = 0;
static int mock_log_error_count = 0;

static void mock_log_info(const char *fmt, ...)  { (void)fmt; mock_log_info_count++; }
static void mock_log_warn(const char *fmt, ...)  { (void)fmt; mock_log_warn_count++; }
static void mock_log_error(const char *fmt, ...) { (void)fmt; mock_log_error_count++; }
static void mock_log_set_suppressed(int s)       { mock_log_suppressed = s; }

static BootState state;

void setUp(void)
{
    memset(&mock_flash, 0, sizeof(mock_flash));
    memset(&mock_uart, 0, sizeof(mock_uart));
    memset(&state, 0, sizeof(state));
    mock_log_suppressed = 0;
    mock_log_info_count = 0;
    mock_log_warn_count = 0;
    mock_log_error_count = 0;

    BootFlashOps flash_ops = {
    .flash_erase_slot   = mock_flash_erase_slot,
    .flash_write        = mock_flash_write,
    .flash_crc_slot     = mock_flash_crc_slot,
    .flash_is_app_valid = mock_flash_is_app_valid,
    .flash_flush        = mock_flash_flush
    };

    BootUartOps uart_ops = {
        .send_frame = mock_uart_send_frame,
        .flush      = mock_uart_flush
    };
    BootLogOps log_ops = {
        .log_info       = mock_log_info,
        .log_warn       = mock_log_warn,
        .log_error      = mock_log_error,
        .set_suppressed = mock_log_set_suppressed
    };

    boot_state_init(&state, &flash_ops, &uart_ops, &log_ops);
    state.boot_window_start_ms = 0;
}

void tearDown(void)
{
}

/* Helper: feed a frame directly (already encoded) */
static void feed_encoded(uint8_t cmd, uint8_t seq,
                         const uint8_t *payload, uint16_t len, uint32_t now_ms)
{
    uint8_t buf[BOOT_FRAME_MAX_SIZE];
    uint16_t n = boot_frame_encode(cmd, seq, payload, len, buf, sizeof(buf));
    for (uint16_t i = 0; i < n; i++) {
        boot_state_feed_byte(&state, buf[i], now_ms);
    }
}

/* -------------------------------------------------------------------------- */
/* Basic command tests                                                        */
/* -------------------------------------------------------------------------- */

void test_ping_returns_ack(void)
{
    feed_encoded(BOOT_CMD_PING, 0x10, NULL, 0, 100);
    TEST_ASSERT_EQUAL_INT(1, mock_uart.sent_count);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(0x10, mock_uart.last_seq);
    TEST_ASSERT_EQUAL_UINT8(0, mock_uart.last_err);
}

void test_info_returns_payload(void)
{
    feed_encoded(BOOT_CMD_INFO, 0x11, NULL, 0, 100);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    /* Frame length = 6 + 16 + 4 = 26 */
    TEST_ASSERT_EQUAL_UINT16(26, mock_uart.frame_len);
}

void test_unknown_cmd_not_dispatched(void)
{
    uint8_t buf[BOOT_FRAME_MAX_SIZE];
    uint16_t n = boot_frame_encode(0x7F, 0x01, NULL, 0, buf, sizeof(buf));
    for (uint16_t i = 0; i < n; i++) {
        boot_state_feed_byte(&state, buf[i], 100);
    }
    /* Parser rejects unknown CMD; boot_state_feed_byte no longer sends NAK */
    TEST_ASSERT_EQUAL_INT(0, mock_uart.sent_count);
}

/* -------------------------------------------------------------------------- */
/* Download flow tests                                                        */
/* -------------------------------------------------------------------------- */

static void make_download_payload(uint8_t *img, uint32_t size, uint32_t *crc_out)
{
    for (uint32_t i = 0; i < size; i++) img[i] = (uint8_t)(i * 3 + 7);
    uint32_t crc = 0xFFFFFFFFUL;
    crc = boot_crc32_update(crc, img, size);
    *crc_out = boot_crc32_final(crc);
}

void test_begin_download_success(void)
{
    uint8_t pl[9];
    pl[0] = SLOT_A;
    uint32_t size = 64;
    uint32_t crc = 0x12345678UL;
    memcpy(&pl[1], &size, 4);
    memcpy(&pl[5], &crc, 4);

    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, pl, 9, 100);

    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_DOWNLOAD, state.state);
    TEST_ASSERT_EQUAL_INT(1, mock_flash.erase_count[SLOT_A]);
    TEST_ASSERT_EQUAL_INT(1, mock_log_suppressed);
}

void test_begin_download_bad_slot(void)
{
    uint8_t pl[9];
    pl[0] = 0x05;
    uint32_t size = 64, crc = 0;
    memcpy(&pl[1], &size, 4);
    memcpy(&pl[5], &crc, 4);

    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, pl, 9, 100);

    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_BAD_ADDRESS, mock_uart.last_err);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);
}

void test_begin_download_size_zero(void)
{
    uint8_t pl[9] = {0};
    pl[0] = SLOT_A;
    uint32_t size = 0, crc = 0;
    memcpy(&pl[1], &size, 4);
    memcpy(&pl[5], &crc, 4);

    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, pl, 9, 100);

    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_BAD_LENGTH, mock_uart.last_err);
}

void test_data_without_begin_is_rejected(void)
{
    uint8_t pl[8] = {0};
    uint32_t off = 0;
    memcpy(&pl[0], &off, 4);
    pl[4] = 0xAA; pl[5] = 0xBB;

    feed_encoded(BOOT_CMD_DATA, 0x01, pl, 6, 100);

    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_BAD_STATE, mock_uart.last_err);
}

void test_full_download_success(void)
{
    uint8_t img[64];
    uint32_t crc;
    make_download_payload(img, sizeof(img), &crc);

    /* BEGIN_DOWNLOAD */
    uint8_t begin[9];
    begin[0] = SLOT_A;
    uint32_t size = sizeof(img);
    memcpy(&begin[1], &size, 4);
    memcpy(&begin[5], &crc, 4);
    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, begin, 9, 100);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_DOWNLOAD, state.state);

    /* Send DATA in 2 chunks of 32 bytes */
    for (uint32_t off = 0; off < sizeof(img); off += 32) {
        uint8_t d[4 + 32];
        memcpy(&d[0], &off, 4);
        memcpy(&d[4], &img[off], 32);
        feed_encoded(BOOT_CMD_DATA, 0x02, d, sizeof(d), 110 + off);
        TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    }

    /* END_DOWNLOAD */
    feed_encoded(BOOT_CMD_END_DOWNLOAD, 0x03, NULL, 0, 200);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);
    TEST_ASSERT_EQUAL_INT(0, mock_log_suppressed);
}

void test_full_download_crc_mismatch(void)
{
    uint8_t img[32];
    uint32_t bad_crc = 0xDEADBEEFUL;

    uint8_t begin[9];
    begin[0] = SLOT_A;
    uint32_t size = sizeof(img);
    memcpy(&begin[1], &size, 4);
    memcpy(&begin[5], &bad_crc, 4);
    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, begin, 9, 100);

    uint8_t d[4 + 32];
    uint32_t off = 0;
    memcpy(&d[0], &off, 4);
    for (int i = 0; i < 32; i++) d[4 + i] = (uint8_t)i;
    feed_encoded(BOOT_CMD_DATA, 0x02, d, sizeof(d), 110);

    feed_encoded(BOOT_CMD_END_DOWNLOAD, 0x03, NULL, 0, 200);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_VERIFY, mock_uart.last_err);
}

void test_data_out_of_range(void)
{
    uint8_t img[32];
    uint32_t crc;
    make_download_payload(img, sizeof(img), &crc);

    uint8_t begin[9];
    begin[0] = SLOT_A;
    uint32_t size = sizeof(img);
    memcpy(&begin[1], &size, 4);
    memcpy(&begin[5], &crc, 4);
    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, begin, 9, 100);

    uint8_t d[4 + 16];
    uint32_t off = 100; /* > size */
    memcpy(&d[0], &off, 4);
    feed_encoded(BOOT_CMD_DATA, 0x02, d, sizeof(d), 110);

    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_BAD_ADDRESS, mock_uart.last_err);
}

void test_abort_returns_to_wait(void)
{
    uint8_t begin[9];
    begin[0] = SLOT_A;
    uint32_t size = 64, crc = 0;
    memcpy(&begin[1], &size, 4);
    memcpy(&begin[5], &crc, 4);
    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, begin, 9, 100);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_DOWNLOAD, state.state);

    feed_encoded(BOOT_CMD_ABORT, 0x02, NULL, 0, 120);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);
}

void test_erase_slot_success(void)
{
    uint8_t pl[1] = {SLOT_A};
    feed_encoded(BOOT_CMD_ERASE_SLOT, 0x01, pl, 1, 100);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(1, mock_flash.erase_count[SLOT_A]);
}

void test_reboot_sets_flag(void)
{
    feed_encoded(BOOT_CMD_REBOOT, 0x01, NULL, 0, 100);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(1, boot_state_should_reboot(&state));
}

void test_jump_to_invalid_slot_nak(void)
{
    uint8_t pl[1] = {SLOT_A};
    /* mock_flash.is_valid[SLOT_A] is 0 */
    feed_encoded(BOOT_CMD_JUMP_TO_APP, 0x01, pl, 1, 100);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_NAK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_UINT8(BOOT_ERR_NO_IMAGE, mock_uart.last_err);
    TEST_ASSERT_EQUAL_INT(0, boot_state_should_jump(&state));
}

void test_jump_to_valid_slot_sets_flag(void)
{
    mock_flash.is_valid[SLOT_A] = 1;
    uint8_t pl[1] = {SLOT_A};
    feed_encoded(BOOT_CMD_JUMP_TO_APP, 0x01, pl, 1, 100);
    TEST_ASSERT_EQUAL_UINT8(BOOT_RSP_ACK, mock_uart.last_cmd);
    TEST_ASSERT_EQUAL_INT(1, boot_state_should_jump(&state));
    TEST_ASSERT_EQUAL_UINT8(SLOT_A, boot_state_jump_slot(&state));
}

/* -------------------------------------------------------------------------- */
/* Timeout / boot window tests                                                */
/* -------------------------------------------------------------------------- */

void test_boot_window_jumps_if_app_valid(void)
{
    mock_flash.is_valid[SLOT_A] = 1;
    state.boot_window_start_ms = 0;

    /* Before window expires */
    boot_state_tick(&state, 100);
    TEST_ASSERT_EQUAL_INT(0, boot_state_should_jump(&state));

    /* After window */
    boot_state_tick(&state, BOOT_BOOT_WINDOW_MS + 1);
    TEST_ASSERT_EQUAL_INT(1, boot_state_should_jump(&state));
    TEST_ASSERT_EQUAL_UINT8(SLOT_A, boot_state_jump_slot(&state));
}

void test_boot_window_stays_if_no_app(void)
{
    mock_flash.is_valid[SLOT_A] = 0;
    boot_state_tick(&state, BOOT_BOOT_WINDOW_MS + 1);
    TEST_ASSERT_EQUAL_INT(0, boot_state_should_jump(&state));
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);
}

void test_ping_extends_boot_window(void)
{
    mock_flash.is_valid[SLOT_A] = 1;
    boot_state_tick(&state, 300);
    TEST_ASSERT_EQUAL_INT(0, boot_state_should_jump(&state));

    feed_encoded(BOOT_CMD_PING, 0x01, NULL, 0, 400);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);

    /* 550 is only 150 ms after PING; window extended, still waiting */
    boot_state_tick(&state, 550);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);

    /* Past 400 + 500 = 900 -> window expires, jumps */
    boot_state_tick(&state, 901);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_JUMPING, state.state);
}

void test_force_wait_never_jumps(void)
{
    mock_flash.is_valid[SLOT_A] = 1;
    boot_state_force_wait(&state);
    boot_state_tick(&state, BOOT_BOOT_WINDOW_MS + 1000);
    TEST_ASSERT_EQUAL_INT(0, boot_state_should_jump(&state));
}

void test_download_inactivity_timeout(void)
{
    uint8_t begin[9];
    begin[0] = SLOT_A;
    uint32_t size = 64, crc = 0;
    memcpy(&begin[1], &size, 4);
    memcpy(&begin[5], &crc, 4);
    feed_encoded(BOOT_CMD_BEGIN_DOWNLOAD, 0x01, begin, 9, 100);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_DOWNLOAD, state.state);

    state.last_activity_ms = 100;
    boot_state_tick(&state, 100 + BOOT_INACTIVITY_MS + 1);
    TEST_ASSERT_EQUAL_INT(BOOT_ST_WAIT_UART, state.state);
    TEST_ASSERT_EQUAL_INT(0, mock_log_suppressed);
}

/* -------------------------------------------------------------------------- */

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_ping_returns_ack);
    RUN_TEST(test_info_returns_payload);
    RUN_TEST(test_unknown_cmd_not_dispatched);
    RUN_TEST(test_begin_download_success);
    RUN_TEST(test_begin_download_bad_slot);
    RUN_TEST(test_begin_download_size_zero);
    RUN_TEST(test_data_without_begin_is_rejected);
    RUN_TEST(test_full_download_success);
    RUN_TEST(test_full_download_crc_mismatch);
    RUN_TEST(test_data_out_of_range);
    RUN_TEST(test_abort_returns_to_wait);
    RUN_TEST(test_erase_slot_success);
    RUN_TEST(test_reboot_sets_flag);
    RUN_TEST(test_jump_to_invalid_slot_nak);
    RUN_TEST(test_jump_to_valid_slot_sets_flag);
    RUN_TEST(test_boot_window_jumps_if_app_valid);
    RUN_TEST(test_boot_window_stays_if_no_app);
    RUN_TEST(test_ping_extends_boot_window);
    RUN_TEST(test_force_wait_never_jumps);
    RUN_TEST(test_download_inactivity_timeout);
    return UNITY_END();
}
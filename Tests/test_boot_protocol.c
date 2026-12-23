#include "unity.h"
#include "boot_protocol.h"
#include "boot_config.h"
#include <string.h>

static BootFrameParser parser;
static BootFrame frame;
static uint8_t tx_buf[BOOT_FRAME_MAX_SIZE + 16];

void setUp(void)
{
    boot_parser_init(&parser);
    memset(&frame, 0, sizeof(frame));
    memset(tx_buf, 0, sizeof(tx_buf));
}

void tearDown(void)
{
}

/* Helper: feed an array of bytes into parser, return last return value */
static int feed_bytes(const uint8_t *bytes, uint16_t len)
{
    int rc = 0;
    for (uint16_t i = 0; i < len; i++) {
        int r = boot_parser_feed_byte(&parser, bytes[i], &frame, i);
        if (r != 0) {
            rc = r;
            break;
        }
    }
    return rc;
}

/* -------------------------------------------------------------------------- */
/* CRC32 tests                                                                */
/* -------------------------------------------------------------------------- */

void test_crc32_standard_vector(void)
{
    const uint8_t data[] = "123456789";
    uint32_t crc = boot_crc32_update(0xFFFFFFFFUL, data, 9);
    crc = boot_crc32_final(crc);
    TEST_ASSERT_EQUAL_HEX32(0xCBF43926UL, crc);
}

void test_crc32_empty(void)
{
    uint32_t crc = boot_crc32_final(0xFFFFFFFFUL);
    TEST_ASSERT_EQUAL_HEX32(0x00000000UL, crc);
}

/* -------------------------------------------------------------------------- */
/* Encoder / decoder round-trip tests                                         */
/* -------------------------------------------------------------------------- */

void test_encode_ping_frame(void)
{
    uint16_t n = boot_frame_encode(BOOT_CMD_PING, 0x42, NULL, 0,
                                   tx_buf, sizeof(tx_buf));
    /* Expected size: 6 header + 0 payload + 4 crc = 10 bytes */
    TEST_ASSERT_EQUAL_UINT16(10, n);

    TEST_ASSERT_EQUAL_UINT8(0xAA, tx_buf[0]);
    TEST_ASSERT_EQUAL_UINT8(0x55, tx_buf[1]);
    TEST_ASSERT_EQUAL_UINT8(BOOT_CMD_PING, tx_buf[2]);
    TEST_ASSERT_EQUAL_UINT8(0x00, tx_buf[3]); /* len lo */
    TEST_ASSERT_EQUAL_UINT8(0x00, tx_buf[4]); /* len hi */
    TEST_ASSERT_EQUAL_UINT8(0x42, tx_buf[5]); /* seq */

    /* Verify CRC */
    uint32_t crc = boot_crc32_update(0xFFFFFFFFUL, &tx_buf[2], 4);
    crc = boot_crc32_final(crc);
    uint32_t got = 0;
    memcpy(&got, &tx_buf[6], 4);
    TEST_ASSERT_EQUAL_HEX32(crc, got);
}

void test_encode_decode_roundtrip_info(void)
{
    uint8_t payload[4] = {1, 2, 3, 4};
    uint16_t n = boot_frame_encode(BOOT_CMD_INFO, 0x11, payload, 4,
                                   tx_buf, sizeof(tx_buf));
    TEST_ASSERT_EQUAL_UINT16(14, n); /* 6 + 4 + 4 */

    int rc = feed_bytes(tx_buf, n);
    TEST_ASSERT_EQUAL_INT(1, rc);
    TEST_ASSERT_EQUAL_UINT8(BOOT_CMD_INFO, frame.cmd);
    TEST_ASSERT_EQUAL_UINT8(0x11, frame.seq);
    TEST_ASSERT_EQUAL_UINT16(4, frame.len);
    TEST_ASSERT_EQUAL_MEMORY(payload, frame.payload, 4);
}

void test_roundtrip_max_payload(void)
{
    uint8_t payload[BOOT_MAX_PAYLOAD];
    for (int i = 0; i < BOOT_MAX_PAYLOAD; i++) payload[i] = (uint8_t)i;

    uint16_t n = boot_frame_encode(BOOT_CMD_DATA, 0x01, payload, BOOT_MAX_PAYLOAD,
                                   tx_buf, sizeof(tx_buf));
    TEST_ASSERT_EQUAL_UINT16(BOOT_FRAME_OVERHEAD + BOOT_MAX_PAYLOAD, n);

    int rc = feed_bytes(tx_buf, n);
    TEST_ASSERT_EQUAL_INT(1, rc);
    TEST_ASSERT_EQUAL_UINT16(BOOT_MAX_PAYLOAD, frame.len);
    TEST_ASSERT_EQUAL_MEMORY(payload, frame.payload, BOOT_MAX_PAYLOAD);
}

/* -------------------------------------------------------------------------- */
/* Error tests                                                                */
/* -------------------------------------------------------------------------- */

void test_bad_crc_returns_error(void)
{
    uint8_t payload[1] = {0x00};
    uint16_t n = boot_frame_encode(BOOT_CMD_PING, 0x01, payload, 0,
                                   tx_buf, sizeof(tx_buf));
    tx_buf[n - 1] ^= 0xFF; /* corrupt CRC */

    int rc = feed_bytes(tx_buf, n);
    TEST_ASSERT_EQUAL_INT(-1, rc);
    TEST_ASSERT_EQUAL_INT(BOOT_PARSER_ERR_BAD_CRC, boot_parser_last_error(&parser));
}

void test_unknown_cmd_returns_error(void)
{
    uint16_t n = boot_frame_encode(0x7F, 0x01, NULL, 0,
                                   tx_buf, sizeof(tx_buf));
    int rc = feed_bytes(tx_buf, n);
    TEST_ASSERT_EQUAL_INT(-2, rc);
    TEST_ASSERT_EQUAL_INT(BOOT_PARSER_ERR_UNKNOWN_CMD, boot_parser_last_error(&parser));
}

void test_resync_after_garbage(void)
{
    const uint8_t garbage[] = {0x00, 0xFF, 0x11, 0x22, 0x33};
    feed_bytes(garbage, sizeof(garbage));

    uint8_t payload[2] = {0xAB, 0xCD};
    uint16_t n = boot_frame_encode(BOOT_CMD_DATA, 0x33, payload, 2,
                                   tx_buf, sizeof(tx_buf));
    int rc = feed_bytes(tx_buf, n);

    TEST_ASSERT_EQUAL_INT(1, rc);
    TEST_ASSERT_EQUAL_UINT8(BOOT_CMD_DATA, frame.cmd);
    TEST_ASSERT_EQUAL_UINT8(0x33, frame.seq);
}

void test_len_overflow_rejected(void)
{
    /* Manually craft header with LEN > BOOT_MAX_PAYLOAD */
    uint8_t bad_hdr[] = {
        0xAA, 0x55,
        BOOT_CMD_DATA,
        0x01, 0x02,  /* LEN = 0x0201 = 513 */
        0x01
    };
    int rc = feed_bytes(bad_hdr, sizeof(bad_hdr));
    TEST_ASSERT_EQUAL_INT(-1, rc);
    TEST_ASSERT_EQUAL_INT(BOOT_PARSER_ERR_BAD_LENGTH, boot_parser_last_error(&parser));
}

void test_parser_reinit_clears_state(void)
{
    uint8_t partial[] = {0xAA, 0x55, BOOT_CMD_PING};
    feed_bytes(partial, sizeof(partial));

    boot_parser_init(&parser);

    uint16_t n = boot_frame_encode(BOOT_CMD_PING, 0x01, NULL, 0,
                                   tx_buf, sizeof(tx_buf));
    int rc = feed_bytes(tx_buf, n);
    TEST_ASSERT_EQUAL_INT(1, rc);
    TEST_ASSERT_EQUAL_UINT8(BOOT_CMD_PING, frame.cmd);
}

int main(void)
{
    UNITY_BEGIN();
    RUN_TEST(test_crc32_standard_vector);
    RUN_TEST(test_crc32_empty);
    RUN_TEST(test_encode_ping_frame);
    RUN_TEST(test_encode_decode_roundtrip_info);
    RUN_TEST(test_roundtrip_max_payload);
    RUN_TEST(test_bad_crc_returns_error);
    RUN_TEST(test_unknown_cmd_returns_error);
    RUN_TEST(test_resync_after_garbage);
    RUN_TEST(test_len_overflow_rejected);
    RUN_TEST(test_parser_reinit_clears_state);
    return UNITY_END();
}
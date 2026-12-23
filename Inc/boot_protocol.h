#ifndef BOOT_PROTOCOL_H
#define BOOT_PROTOCOL_H

#include <stdint.h>
#include <stddef.h>
#include "boot_config.h"

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Frame constants                                                            */
/* -------------------------------------------------------------------------- */
#define BOOT_SOF1               0xAAU
#define BOOT_SOF2               0x55U

#define BOOT_HDR_SIZE           5U      /* SOF1 + SOF2 + CMD + LEN(2) + SEQ(1) = 7? */
/* Note: header before payload is SOF1(1)+SOF2(1)+CMD(1)+LEN(2)+SEQ(1) = 6 bytes */
#define BOOT_FRAME_HDR_SIZE     6U
#define BOOT_CRC_SIZE           4U
#define BOOT_FRAME_OVERHEAD     (BOOT_FRAME_HDR_SIZE + BOOT_CRC_SIZE)
#define BOOT_FRAME_MAX_SIZE     (BOOT_FRAME_OVERHEAD + BOOT_MAX_PAYLOAD)

/* -------------------------------------------------------------------------- */
/* Command IDs (Host -> Bootloader)                                           */
/* -------------------------------------------------------------------------- */
#define BOOT_CMD_PING           0x01U
#define BOOT_CMD_INFO           0x02U
#define BOOT_CMD_BEGIN_DOWNLOAD 0x03U
#define BOOT_CMD_DATA           0x04U
#define BOOT_CMD_END_DOWNLOAD   0x05U
#define BOOT_CMD_ABORT          0x06U
#define BOOT_CMD_JUMP_TO_APP    0x07U
#define BOOT_CMD_REBOOT         0x08U
#define BOOT_CMD_ERASE_SLOT     0x09U

/* -------------------------------------------------------------------------- */
/* Response IDs (Bootloader -> Host)                                          */
/* -------------------------------------------------------------------------- */
#define BOOT_RSP_ACK            0x80U
#define BOOT_RSP_NAK            0x81U

/* -------------------------------------------------------------------------- */
/* Error codes                                                                */
/* -------------------------------------------------------------------------- */
#define BOOT_ERR_OK             0x00U
#define BOOT_ERR_BAD_CRC        0x01U
#define BOOT_ERR_UNKNOWN_CMD    0x02U
#define BOOT_ERR_BAD_LENGTH     0x03U
#define BOOT_ERR_BAD_STATE      0x04U
#define BOOT_ERR_FLASH_ERASE    0x05U
#define BOOT_ERR_FLASH_WRITE    0x06U
#define BOOT_ERR_VERIFY         0x07U
#define BOOT_ERR_BAD_ADDRESS    0x08U
#define BOOT_ERR_TIMEOUT        0x09U
#define BOOT_ERR_NO_IMAGE       0x0AU

/* -------------------------------------------------------------------------- */
/* Parsed frame structure                                                     */
/* -------------------------------------------------------------------------- */
typedef struct {
    uint8_t  cmd;
    uint8_t  seq;
    uint16_t len;
    uint8_t  payload[BOOT_MAX_PAYLOAD];
} BootFrame;

/* -------------------------------------------------------------------------- */
/* Parser errors                                                              */
/* -------------------------------------------------------------------------- */
typedef enum {
    BOOT_PARSER_OK = 0,
    BOOT_PARSER_ERR_BAD_CRC = 1,
    BOOT_PARSER_ERR_BAD_LENGTH = 2,
    BOOT_PARSER_ERR_UNKNOWN_CMD = 3
} BootParserError;

/* -------------------------------------------------------------------------- */
/* Parser state machine                                                       */
/* -------------------------------------------------------------------------- */
typedef enum {
    BOOT_PARSE_SOF1 = 0,
    BOOT_PARSE_SOF2,
    BOOT_PARSE_CMD,
    BOOT_PARSE_LEN_LO,
    BOOT_PARSE_LEN_HI,
    BOOT_PARSE_SEQ,
    BOOT_PARSE_PAYLOAD,
    BOOT_PARSE_CRC0,
    BOOT_PARSE_CRC1,
    BOOT_PARSE_CRC2,
    BOOT_PARSE_CRC3
} BootParseStep;

typedef struct {
    BootParseStep step;
    uint8_t  cmd;
    uint8_t  seq;
    uint16_t len;
    uint16_t payload_idx;
    uint8_t  crc_bytes[4];
    uint32_t running_crc;
    uint8_t  frame_buf[BOOT_FRAME_MAX_SIZE];
    uint16_t frame_buf_idx;
    uint8_t  last_seq;
    BootParserError last_error;
    uint32_t last_byte_ms;
} BootFrameParser;

/* -------------------------------------------------------------------------- */
/* API                                                                        */
/* -------------------------------------------------------------------------- */
void     boot_parser_init(BootFrameParser *p);

/* Feed one byte. Returns:
 *   1  -> complete valid frame parsed into *out
 *   0  -> still receiving / waiting for SOF
 *  -1  -> error (check boot_parser_last_error) */
int      boot_parser_feed_byte(BootFrameParser *p, uint8_t byte,
                               BootFrame *out, uint32_t now_ms);

BootParserError boot_parser_last_error(const BootFrameParser *p);

/* CRC32 helpers (IEEE 802.3 / zlib) */
uint32_t boot_crc32_update(uint32_t crc, const uint8_t *data, uint32_t len);
uint32_t boot_crc32_final(uint32_t crc);

/* Frame encoder: returns total frame length written to out_buf, or 0 on error */
uint16_t boot_frame_encode(uint8_t cmd, uint8_t seq,
                           const uint8_t *payload, uint16_t len,
                           uint8_t *out_buf, uint16_t out_buf_cap);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_PROTOCOL_H */
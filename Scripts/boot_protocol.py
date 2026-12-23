#!/usr/bin/env python3
"""
Bootloader UART Protocol (Host-side implementation)
Matches Docs/PROTOCOL.md v1.0 byte-for-byte.
"""

import struct
import zlib

# ---------------------------------------------------------------------------
# Constants
# ---------------------------------------------------------------------------
SOF1 = 0xAA
SOF2 = 0x55

FRAME_HDR_SIZE = 6          # SOF1 + SOF2 + CMD + LEN(2) + SEQ
CRC_SIZE = 4
MAX_PAYLOAD = 256
FRAME_OVERHEAD = FRAME_HDR_SIZE + CRC_SIZE
FRAME_MAX_SIZE = FRAME_OVERHEAD + MAX_PAYLOAD

# Commands (Host -> Bootloader)
CMD_PING           = 0x01
CMD_INFO           = 0x02
CMD_BEGIN_DOWNLOAD = 0x03
CMD_DATA           = 0x04
CMD_END_DOWNLOAD   = 0x05
CMD_ABORT          = 0x06
CMD_JUMP_TO_APP    = 0x07
CMD_REBOOT         = 0x08
CMD_ERASE_SLOT     = 0x09

# Responses (Bootloader -> Host)
RSP_ACK = 0x80
RSP_NAK = 0x81

# Error codes
ERR_OK           = 0x00
ERR_BAD_CRC      = 0x01
ERR_UNKNOWN_CMD  = 0x02
ERR_BAD_LENGTH   = 0x03
ERR_BAD_STATE    = 0x04
ERR_FLASH_ERASE  = 0x05
ERR_FLASH_WRITE  = 0x06
ERR_VERIFY       = 0x07
ERR_BAD_ADDRESS  = 0x08
ERR_TIMEOUT      = 0x09
ERR_NO_IMAGE     = 0x0A

ERROR_NAMES = {
    ERR_OK: "OK",
    ERR_BAD_CRC: "BAD_CRC",
    ERR_UNKNOWN_CMD: "UNKNOWN_CMD",
    ERR_BAD_LENGTH: "BAD_LENGTH",
    ERR_BAD_STATE: "BAD_STATE",
    ERR_FLASH_ERASE: "FLASH_ERASE",
    ERR_FLASH_WRITE: "FLASH_WRITE",
    ERR_VERIFY: "VERIFY",
    ERR_BAD_ADDRESS: "BAD_ADDRESS",
    ERR_TIMEOUT: "TIMEOUT",
    ERR_NO_IMAGE: "NO_IMAGE",
}

# Slots
SLOT_A = 0
SLOT_B = 1
SLOT_ACTIVE = 0xFF


# ---------------------------------------------------------------------------
# CRC32 (IEEE 802.3 / zlib) — same as boot_protocol.c
# ---------------------------------------------------------------------------
def crc32_update(crc: int, data: bytes) -> int:
    return zlib.crc32(data, crc & 0xFFFFFFFF) & 0xFFFFFFFF


def crc32_final(crc: int) -> int:
    # zlib.crc32 already does init 0xFFFFFFFF and final XOR internally when
    # called with default; to match our C implementation exactly, use it as:
    # C: crc = 0xFFFFFFFF; update(...); ~crc
    # Python zlib.crc32(data) == that sequence.
    # Here we keep separate update/final to mirror C state.
    return (~crc) & 0xFFFFFFFF


def crc32_bytes(data: bytes) -> int:
    return zlib.crc32(data) & 0xFFFFFFFF


# ---------------------------------------------------------------------------
# Frame encoding
# ---------------------------------------------------------------------------
def encode_frame(cmd: int, seq: int, payload: bytes = b"") -> bytes:
    if len(payload) > MAX_PAYLOAD:
        raise ValueError(f"Payload too large: {len(payload)} > {MAX_PAYLOAD}")

    body = struct.pack("<BHB", cmd, len(payload), seq & 0xFF) + payload
    crc = crc32_bytes(body)
    return bytes([SOF1, SOF2]) + body + struct.pack("<I", crc)


# ---------------------------------------------------------------------------
# Frame parser (streaming)
# ---------------------------------------------------------------------------
class FrameParser:
    """Feed bytes one by one or in chunks; returns complete frames."""

    def __init__(self):
        self.buf = bytearray()
        self.frames = []

    def feed(self, data: bytes):
        self.buf.extend(data)

        while True:
            # Locate SOF1 SOF2
            idx = self.buf.find(bytes([SOF1, SOF2]))
            if idx < 0:
                # Keep last byte in case it's SOF1
                if len(self.buf) > 1:
                    self.buf = self.buf[-1:]
                break
            if idx > 0:
                # Drop garbage before SOF; but record it for log demux
                self.buf = self.buf[idx:]

            # Need at least header + CRC to proceed
            if len(self.buf) < FRAME_HDR_SIZE + CRC_SIZE:
                break

            cmd = self.buf[2]
            length = self.buf[3] | (self.buf[4] << 8)
            seq = self.buf[5]

            if length > MAX_PAYLOAD:
                # Bad length: drop this SOF and resync
                del self.buf[:2]
                continue

            total = FRAME_HDR_SIZE + length + CRC_SIZE
            if len(self.buf) < total:
                break  # wait for more bytes

            body = bytes(self.buf[2:FRAME_HDR_SIZE + length])
            rx_crc = struct.unpack_from("<I", self.buf, FRAME_HDR_SIZE + length)[0]
            calc_crc = crc32_bytes(body)

            if rx_crc != calc_crc:
                # Corrupt; drop SOF and resync
                del self.buf[:2]
                continue

            payload = bytes(self.buf[FRAME_HDR_SIZE:FRAME_HDR_SIZE + length])
            self.frames.append((cmd, seq, payload, rx_crc))
            del self.buf[:total]


# ---------------------------------------------------------------------------
# Payload helpers
# ---------------------------------------------------------------------------
def pack_begin_download(slot: int, image_size: int, image_crc: int) -> bytes:
    return struct.pack("<BII", slot & 0xFF, image_size & 0xFFFFFFFF,
                       image_crc & 0xFFFFFFFF)


def unpack_begin_download(payload: bytes):
    return struct.unpack("<BII", payload[:9])


def pack_data(offset: int, chunk: bytes) -> bytes:
    return struct.pack("<I", offset & 0xFFFFFFFF) + chunk


def unpack_data(payload: bytes):
    offset = struct.unpack_from("<I", payload, 0)[0]
    return offset, payload[4:]


def pack_jump(slot: int) -> bytes:
    return struct.pack("<B", slot & 0xFF)


def unpack_jump(payload: bytes):
    return payload[0]


def pack_erase_slot(slot: int) -> bytes:
    return struct.pack("<B", slot & 0xFF)


def unpack_erase_slot(payload: bytes):
    return payload[0]


def unpack_info(payload: bytes):
    if len(payload) < 16:
        return None
    proto_major, proto_minor, bl_major, bl_minor, bl_patch, active = \
        struct.unpack_from("<BBBBBB", payload, 0)
    slot_a_size, slot_b_size, max_payload = struct.unpack_from("<IIH", payload, 6)
    return {
        "proto_major": proto_major,
        "proto_minor": proto_minor,
        "bl_major": bl_major,
        "bl_minor": bl_minor,
        "bl_patch": bl_patch,
        "active_slot": active,
        "slot_a_size": slot_a_size,
        "slot_b_size": slot_b_size,
        "max_payload": max_payload,
    }


def error_name(code: int) -> str:
    return ERROR_NAMES.get(code, f"ERR_{code:02X}")
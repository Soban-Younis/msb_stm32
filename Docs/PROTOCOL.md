# Bootloader UART Protocol Specification

Version: 1.0 (Phase 1 — single-image bootloader)  
Status: Draft / Implementation baseline

This document defines the UART communication protocol used between the host flashing tool and the STM32 secure bootloader.

The application firmware lives outside this repository. This repository contains only the bootloader. The host tool and the bootloader must implement this protocol byte-for-byte.

---

## 1. Transport

- **Interface**: USART2 on NUCLEO-L452RE (PA2 = TX, PA3 = RX)
- **Physical path**: ST-Link Virtual COM Port over USB
- **Host device on Ubuntu**: `/dev/ttyACM0` (may vary)
- **Serial settings**: 115200 baud, 8 data bits, no parity, 1 stop bit (8N1)
- **Flow control**: none
- **Byte order**: little-endian for all multi-byte integer fields
- **Maximum payload length**: 256 bytes (fixed for v1.0)

---

## 2. Frame Format

Every message in both directions (host → bootloader and bootloader → host) uses the same frame layout:

| Field   | Size   | Description                                         |
|---------|--------|-----------------------------------------------------|
| SOF1    | 1 B    | `0xAA` Frame start marker, first byte               |
| SOF2    | 1 B    | `0x55` Frame start marker, second byte              |
| CMD     | 1 B    | Command or response identifier                      |
| LEN     | 2 B LE | Payload length in bytes, 0..256                     |
| SEQ     | 1 B    | Sequence number, 0..255, wraps around               |
| PAYLOAD | LEN    | Command-specific payload bytes                      |
| CRC32   | 4 B LE | IEEE 802.3 CRC-32 over CMD + LEN + SEQ + PAYLOAD    |

**Notes:**

- CRC32 covers the bytes from `CMD` through the last payload byte. `SOF1` and `SOF2` are **not** included in the CRC.
- CRC32 polynomial and initialization are the standard IEEE 802.3 (`zlib.crc32`: reflected, init `0xFFFFFFFF`, final XOR `0xFFFFFFFF`).
- If the receiver sees a corrupt frame, it discards bytes until it finds the next valid `SOF1 SOF2` pair.
- The transmitter increments `SEQ` by 1 for each new frame, modulo 256.
- The receiver echoes the received `SEQ` in its ACK or NAK response.
- A frame with `LEN > 256` is invalid and must be rejected with `NAK ERROR_BAD_LENGTH`.

---

## 3. Command and Response Identifiers

### Host → Bootloader

| Code | Command        |
|------|----------------|
| 0x01 | PING           |
| 0x02 | INFO           |
| 0x03 | BEGIN_DOWNLOAD |
| 0x04 | DATA           |
| 0x05 | END_DOWNLOAD   |
| 0x06 | ABORT          |
| 0x07 | JUMP_TO_APP    |
| 0x08 | REBOOT         |
| 0x09 | ERASE_SLOT     |

### Bootloader → Host

| Code | Response |
|------|----------|
| 0x80 | ACK      |
| 0x81 | NAK      |

Any unknown `CMD` value must be answered with `NAK ERROR_UNKNOWN_CMD`.

---

## 4. Response Payload Format

### ACK (`CMD = 0x80`)

`LEN = 0` for most commands, unless the command defines return data. When return data is required, it is placed in the ACK payload.

### NAK (`CMD = 0x81`)

`LEN = 1`, `PAYLOAD[0] = error code`.

| Code | Name                | Meaning                                             |
|------|---------------------|-----------------------------------------------------|
| 0x00 | OK                  | Not used in NAK                                     |
| 0x01 | ERROR_BAD_CRC       | CRC32 mismatch on received frame                    |
| 0x02 | ERROR_UNKNOWN_CMD   | Unrecognized command id                             |
| 0x03 | ERROR_BAD_LENGTH    | LEN out of range or unexpected for command          |
| 0x04 | ERROR_BAD_STATE     | Command not valid in current bootloader state       |
| 0x05 | ERROR_FLASH_ERASE   | Flash erase failed                                  |
| 0x06 | ERROR_FLASH_WRITE   | Flash write failed                                  |
| 0x07 | ERROR_VERIFY        | Image CRC or validity check failed                  |
| 0x08 | ERROR_BAD_ADDRESS   | Offset or address out of allowed range              |
| 0x09 | ERROR_TIMEOUT       | Transfer timed out on bootloader side               |
| 0x0A | ERROR_NO_IMAGE      | No valid image present                              |

---

## 5. Command Definitions

### 5.1 PING (`0x01`)

- **Direction**: Host → Bootloader
- **Payload**: none (`LEN = 0`)
- **Response**: ACK (`LEN = 0`)

Check that the bootloader is alive and in UART-capable mode. Also used by the host during the boot window to keep the bootloader from jumping to the application.

### 5.2 INFO (`0x02`)

- **Direction**: Host → Bootloader
- **Payload**: none (`LEN = 0`)
- **Response**: ACK with payload (16 bytes)

| Offset | Size | Field                         |
|--------|------|-------------------------------|
| 0..1   | 2 B  | Protocol version (major, minor) |
| 2      | 1 B  | Bootloader version major      |
| 3      | 1 B  | Bootloader version minor      |
| 4      | 1 B  | Bootloader version patch      |
| 5      | 1 B  | Active slot (0 = A, 1 = B)    |
| 6..9   | 4 B  | Slot A size in bytes (LE), 0 if empty |
| 10..13 | 4 B  | Slot B size in bytes (LE), 0 if empty |
| 14..15 | 2 B  | Maximum payload length (LE), fixed 256 in v1.0 |

### 5.3 BEGIN_DOWNLOAD (`0x03`)

- **Direction**: Host → Bootloader
- **Response**: ACK (`LEN = 0`) or NAK

| Offset | Size | Field                       |
|--------|------|-----------------------------|
| 0      | 1 B  | Target slot (0 = A, 1 = B)  |
| 1..4   | 4 B  | Image size in bytes (LE), > 0 and ≤ slot capacity |
| 5..8   | 4 B  | Image CRC32 over the full image payload (LE) |

**Behavior:**

- Bootloader validates slot id, size, and range.
- Bootloader erases the target slot pages.
- Bootloader enters `DOWNLOAD` state and expects `DATA` frames at offset 0.
- Image payload does not include any host wrapper; it is the raw binary written to the slot start address.

### 5.4 DATA (`0x04`)

- **Direction**: Host → Bootloader
- **Response**: ACK (`LEN = 0`) or NAK

| Offset | Size | Field                              |
|--------|------|------------------------------------|
| 0..3   | 4 B  | Offset within the target slot (LE) |
| 4..N   | var  | Chunk data (up to 252 bytes)       |

**Behavior:**

- Bootloader writes chunk bytes at `slot_base + offset`.
- Writes are idempotent for retries: re-sending the same offset rewrites the same flash bytes.
- Offset must be aligned as required by STM32L4 flash programming. The bootloader may buffer partial double-words internally, but the host **SHOULD** send chunks aligned to 8 bytes whenever possible.
- `offset + chunk_length` must not exceed declared image size.
- Any offset outside range or before the start returns `NAK ERROR_BAD_ADDRESS`.
- If not in `DOWNLOAD` state, returns `NAK ERROR_BAD_STATE`.

### 5.5 END_DOWNLOAD (`0x05`)

- **Direction**: Host → Bootloader
- **Payload**: none (`LEN = 0`)
- **Response**: ACK (`LEN = 0`) or NAK

**Behavior:**

- Bootloader verifies that received image size equals the declared size, and that computed CRC32 equals the declared CRC32 from `BEGIN_DOWNLOAD`.
- In Phase 3, this is also where signature verification occurs.
- On success: bootloader marks the slot valid in metadata, exits `DOWNLOAD` state, and returns ACK.
- On failure: returns `NAK ERROR_VERIFY`, slot remains marked invalid.

### 5.6 ABORT (`0x06`)

- **Direction**: Host → Bootloader
- **Payload**: none (`LEN = 0`)
- **Response**: ACK (`LEN = 0`)

**Behavior:**

- If in `DOWNLOAD` state, bootloader discards progress, leaves `DOWNLOAD` state, and does not mark the slot valid.
- Safe to call in any state.

### 5.7 JUMP_TO_APP (`0x07`)

- **Direction**: Host → Bootloader
- **Response**: ACK (`LEN = 0`), then bootloader immediately jumps

| Offset | Size | Field                       |
|--------|------|-----------------------------|
| 0      | 1 B  | Target slot (0 = A, 1 = B), or `0xFF` to use active slot |

**Behavior:**

- Bootloader checks image validity for the requested slot.
- If invalid, returns `NAK ERROR_NO_IMAGE` and does not jump.
- If valid, returns ACK and then performs the jump: disable interrupts, deinit peripherals, set `SCB->VTOR` to slot base, set MSP from vector table, jump to reset handler.

### 5.8 REBOOT (`0x08`)

- **Direction**: Host → Bootloader
- **Payload**: none (`LEN = 0`)
- **Response**: ACK (`LEN = 0`), then bootloader resets MCU

**Behavior:**

- Bootloader sends ACK, waits briefly for UART TX completion, then calls `NVIC_SystemReset()`.
- After reset, bootloader enters its normal boot window.

### 5.9 ERASE_SLOT (`0x09`)

- **Direction**: Host → Bootloader
- **Response**: ACK (`LEN = 0`) or NAK

| Offset | Size | Field                       |
|--------|------|-----------------------------|
| 0      | 1 B  | Target slot (0 = A, 1 = B)  |

**Behavior:**

- Erases all pages of the given slot and marks it invalid in metadata.
- Does not modify the other slot.
- If slot id invalid, returns `NAK ERROR_BAD_ADDRESS`.

---

## 6. Bootloader State Machine

### States

- **IDLE** — Normal startup, no active transfer
- **WAIT_UART** — Listening for a host frame during boot window
- **DOWNLOAD** — Receiving `DATA` frames for an active `BEGIN_DOWNLOAD`
- **JUMPING** — ACK sent for `JUMP_TO_APP`, performing jump sequence

### Transitions

- `Reset → WAIT_UART`

**WAIT_UART:**

- On valid `PING`, `INFO`, or `BEGIN_DOWNLOAD`: stay in `WAIT_UART` or move to `DOWNLOAD` (for `BEGIN_DOWNLOAD`).
- On boot window timeout (500 ms):
  - If active slot image is valid → `JUMPING`
  - Else → `WAIT_UART` indefinitely (LED indicates no valid image)
- If user button held at reset → `WAIT_UART` indefinitely (recovery mode)

**DOWNLOAD:**

- Valid `DATA` frames → stay in `DOWNLOAD`, write chunks
- `END_DOWNLOAD` → verify; on success → `WAIT_UART`/`IDLE`; on failure → `WAIT_UART`, `NAK ERROR_VERIFY`
- `ABORT` → `WAIT_UART`
- Inactivity timeout (10 s without a valid frame) → abort transfer, return to `WAIT_UART`

**Any state:**

- `REBOOT` → ACK then reset
- `JUMP_TO_APP` → validate, ACK, jump

### Boot Window

After reset, bootloader remains in `WAIT_UART` for **500 ms**. Any valid frame received during this window keeps it in bootloader mode. If no frame arrives and the active slot is valid, bootloader jumps to the application. This allows one-shot host workflows to catch the bootloader without a button.

### Button Override

Holding the user button (**PC13**, active low) during reset keeps the bootloader in `WAIT_UART` indefinitely. This is the recovery path when no valid app is present or when the host is not attached.

---

## 7. Timing and Retries

### Host Side

- Per-frame ACK timeout: **500 ms**
- Retries per frame: **3**
- On repeated NAK or timeout: abort transfer and report error
- Inter-frame delay: none required; bootloader ACKs each `DATA` frame

### Bootloader Side

- Mid-download inactivity timeout: **10 s**
- Boot window: **500 ms** after reset
- Response time: bootloader should ACK `DATA` within **100 ms**

### Throughput Reference

- At 115200 baud, a 256-byte payload frame is approximately 22 ms on the wire.
- A 224 KB image (Slot A capacity) transfers in roughly **10–12 seconds** including ACKs.

---

## 8. Memory Layout (Fixed)

| Range                   | Size   | Region                                    |
|-------------------------|--------|-------------------------------------------|
| `0x08000000 – 0x08007FFF` | 32 KB  | Bootloader                                |
| `0x08008000 – 0x0803FFFF` | 224 KB | Slot A (application image)                |
| `0x08040000 – 0x08077FFF` | 224 KB | Slot B (reserved for Phase 2)             |
| `0x08078000 – 0x0807FFFF` | 32 KB  | Metadata (2 KB pages reserved)            |

- Flash page size on STM32L452: **2 KB**
- Programming granularity: **64-bit double-word**

Phase 1 uses **Bootloader** and **Slot A** only. Slot B and Metadata regions are reserved and must not be used by the application.

---

## 9. Image Format

Phase 1 image is a raw binary (`.bin`) written to the slot start address.

Phase 3 will prepend a signed header containing:

- `magic`, `image_size`, `payload_crc32`, `version`, `flags`, `signature`

The frame protocol will not change. The signature will be verified during `END_DOWNLOAD` before the slot is marked valid.

---

## 10. Error Handling Summary

| Condition                              | Response                        |
|----------------------------------------|---------------------------------|
| Bad CRC on received frame              | `NAK ERROR_BAD_CRC`, no state change |
| Unknown CMD                            | `NAK ERROR_UNKNOWN_CMD`         |
| Invalid LEN                            | `NAK ERROR_BAD_LENGTH`          |
| Command invalid for current state      | `NAK ERROR_BAD_STATE`           |
| Flash erase/program failure            | `NAK ERROR_FLASH_ERASE` / `ERROR_FLASH_WRITE` |
| Image CRC mismatch at `END_DOWNLOAD`   | `NAK ERROR_VERIFY`              |
| Offset out of range                    | `NAK ERROR_BAD_ADDRESS`         |
| No valid image on `JUMP_TO_APP`        | `NAK ERROR_NO_IMAGE`            |

On NAK, host may retry the same frame up to 3 times. On unrecoverable error, host sends `ABORT` and reports failure.

---

## 11. Versioning

Protocol version is `major.minor`.

- **Major change**: incompatible frame format or command semantics
- **Minor change**: additive commands or fields that old hosts can ignore

v1.0 defines the frame format, command set, and Phase 1 single-image flow. Future versions may add commands for dual-image metadata and signature verification without breaking v1.0 frame parsing.

---

## 12. Security Notes (Phase 3 Placeholder)

Phase 1 and Phase 2 do not authenticate images. Any host with UART access can replace the application image.

Phase 3 will add:

- **ECDSA P-256** signature over image payload and header
- Public key stored in bootloader (protected by **WRP** and **RDP Level 1**)
- Signature verification during `END_DOWNLOAD`
- Optional anti-rollback using a monotonic version counter in metadata

The frame format and command set in this document are designed so that signature verification can be added without changing the wire protocol.

---

*End of document.*
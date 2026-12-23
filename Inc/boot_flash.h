#ifndef BOOT_FLASH_H
#define BOOT_FLASH_H

#include <stdint.h>
#include "boot_config.h"
#include "boot_state.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Initialize flash subsystem (clears internal alignment buffers) */
int boot_flash_init(void);

/* Return HAL-backed operations table for boot_state */
BootFlashOps boot_flash_ops(void);

/* Check whether a valid application image appears present in the given slot.
 * Phase 1 check: initial MSP within RAM range and Reset_Handler within slot range. */
int boot_flash_is_app_valid(uint8_t slot);

/* Erase all 2 KB pages of a slot */
int boot_flash_erase_slot(uint8_t slot);

/* Program bytes at absolute flash address. Handles 64-bit double-word alignment
 * via a small internal buffer; flush partial double-word at slot end if needed. */
int boot_flash_write(uint32_t abs_addr, const uint8_t *data, uint32_t len);

/* Compute CRC32 over a region of flash memory */
uint32_t boot_flash_crc_region(uint32_t addr, uint32_t len);

int boot_flash_flush(void);

#ifdef __cplusplus
}
#endif

#endif /* BOOT_FLASH_H */
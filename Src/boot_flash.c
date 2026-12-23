#include "boot_flash.h"
#include "stm32l4xx_hal.h"
#include "boot_protocol.h"
#include <string.h>

/* Internal state for 64-bit double-word programming buffer */
static struct {
    uint32_t base_addr;      /* aligned 8-byte base of current buffer */
    uint8_t  buf[8];
    uint8_t  used;
    int      active;
} s_flash_dw;

static int flash_flush_dw(void);

int boot_flash_init(void)
{
    memset(&s_flash_dw, 0, sizeof(s_flash_dw));
    return 1;
}

static int flash_program_dw(uint32_t aligned_addr, const uint8_t dw[8])
{
    uint64_t val;
    memcpy(&val, dw, 8);

    if (HAL_FLASH_Program(FLASH_TYPEPROGRAM_DOUBLEWORD, aligned_addr, val) != HAL_OK) {
        return -1;
    }
    return 0;
}

int boot_flash_flush(void)
{
    if (HAL_FLASH_Unlock() != HAL_OK) return -1;
    int rc = flash_flush_dw();
    HAL_FLASH_Lock();
    return rc;
}

static int flash_flush_dw(void)
{
    if (!s_flash_dw.active || s_flash_dw.used == 0) {
        s_flash_dw.active = 0;
        s_flash_dw.used = 0;
        return 0;
    }
    /* Pad remaining bytes with 0xFF (erased flash value) */
    while (s_flash_dw.used < 8) {
        s_flash_dw.buf[s_flash_dw.used++] = 0xFF;
    }
    int rc = flash_program_dw(s_flash_dw.base_addr, s_flash_dw.buf);
    s_flash_dw.active = 0;
    s_flash_dw.used = 0;
    return rc;
}

int boot_flash_erase_slot(uint8_t slot)
{
    if (!boot_slot_is_valid(slot)) return -1;

    uint32_t addr = boot_slot_base(slot);
    uint32_t size = boot_slot_size(slot);
    uint32_t pages = size / BOOT_FLASH_PAGE_SIZE;

    /* Flush any pending double-word before erase */
    if (flash_flush_dw() != 0) return -1;

    if (HAL_FLASH_Unlock() != HAL_OK) return -1;

    FLASH_EraseInitTypeDef erase = {0};
    erase.TypeErase = FLASH_TYPEERASE_PAGES;
    erase.Banks     = FLASH_BANK_1;          /* STM32L452 is single bank */
    erase.Page      = (addr - FLASH_BASE_ADDR) / BOOT_FLASH_PAGE_SIZE;
    erase.NbPages   = pages;

    uint32_t page_err = 0;
    HAL_StatusTypeDef st = HAL_FLASHEx_Erase(&erase, &page_err);

    HAL_FLASH_Lock();

    if (st != HAL_OK) {
        return -1;
    }
    return 0;
}

int boot_flash_write(uint32_t abs_addr, const uint8_t *data, uint32_t len)
{
    if (!data || len == 0) return 0;

    /* Validate address within known slots */
    uint32_t a = abs_addr;
    uint32_t end = abs_addr + len;
    int in_a = (a >= SLOT_A_ADDR && end <= SLOT_A_END + 1);
    int in_b = (a >= SLOT_B_ADDR && end <= SLOT_B_END + 1);
    if (!in_a && !in_b) return -1;

    if (HAL_FLASH_Unlock() != HAL_OK) return -1;

    uint32_t pos = 0;
    int rc = 0;

    while (pos < len) {
        uint32_t cur = abs_addr + pos;
        uint32_t aligned = cur & ~0x7UL;
        // uint8_t  offset  = (uint8_t)(cur & 0x7UL);

        if (!s_flash_dw.active) {
            /* Start a new 8-byte buffer */
            s_flash_dw.active = 1;
            s_flash_dw.base_addr = aligned;
            s_flash_dw.used = 0;
            memset(s_flash_dw.buf, 0xFF, 8);
        } else if (s_flash_dw.base_addr != aligned) {
            /* Address jumped to a different double-word: flush previous */
            if (flash_flush_dw() != 0) { rc = -1; break; }
            s_flash_dw.active = 1;
            s_flash_dw.base_addr = aligned;
            s_flash_dw.used = 0;
            memset(s_flash_dw.buf, 0xFF, 8);
        }

        /* Copy bytes into buffer at offset */
        while (pos < len && s_flash_dw.used < 8) {
            uint32_t idx = (abs_addr + pos) & 0x7UL;
            s_flash_dw.buf[idx] = data[pos];
            pos++;
            if (s_flash_dw.used < idx + 1) s_flash_dw.used = (uint8_t)(idx + 1);
        }

        if (s_flash_dw.used == 8) {
            if (flash_flush_dw() != 0) { rc = -1; break; }
        }
    }

    /* Note: do not flush partial buffer here if more chunks are expected;
     * END_DOWNLOAD or slot erase flushes the remainder. */
    HAL_FLASH_Lock();
    return rc;
}

uint32_t boot_flash_crc_region(uint32_t addr, uint32_t len)
{
    uint32_t crc = 0xFFFFFFFFUL;
    const uint8_t *p = (const uint8_t *)addr;
    crc = boot_crc32_update(crc, p, len);
    return ~crc;
}

int boot_flash_is_app_valid(uint8_t slot)
{
    if (!boot_slot_is_valid(slot)) return 0;

    uint32_t base = boot_slot_base(slot);
    const uint32_t *vt = (const uint32_t *)base;

    uint32_t msp   = vt[0];
    uint32_t reset = vt[1];

    /* MSP must point into RAM */
    if (msp < RAM_BASE_ADDR || msp > (RAM_BASE_ADDR + RAM_SIZE)) {
        return 0;
    }
    /* Reset handler must lie inside the slot */
    if (reset < base || reset >= base + boot_slot_size(slot)) {
        return 0;
    }
    /* Reject erased flash (all 0xFF) */
    if (msp == 0xFFFFFFFFUL || reset == 0xFFFFFFFFUL) {
        return 0;
    }
    return 1;
}

/* HAL-backed ops table */
static int ops_erase_slot(uint8_t slot) { return boot_flash_erase_slot(slot); }
static int ops_write(uint32_t addr, const uint8_t *data, uint32_t len) {
    return boot_flash_write(addr, data, len);
}
static uint32_t ops_crc_slot(uint8_t slot, uint32_t size) {
    return boot_flash_crc_region(boot_slot_base(slot), size);
}
static int ops_is_valid(uint8_t slot) { return boot_flash_is_app_valid(slot); }

static int ops_flush(void) { return boot_flash_flush(); }

BootFlashOps boot_flash_ops(void)
{
    BootFlashOps ops;
    ops.flash_erase_slot   = ops_erase_slot;
    ops.flash_write        = ops_write;
    ops.flash_crc_slot     = ops_crc_slot;
    ops.flash_is_app_valid = ops_is_valid;
    ops.flash_flush        = ops_flush;
    return ops;
}
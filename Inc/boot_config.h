#ifndef BOOT_CONFIG_H
#define BOOT_CONFIG_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* -------------------------------------------------------------------------- */
/* Version information                                                        */
/* -------------------------------------------------------------------------- */
#define BOOT_VERSION_MAJOR   0
#define BOOT_VERSION_MINOR   1
#define BOOT_VERSION_PATCH   0

#define BOOT_PROTO_VER_MAJOR 1
#define BOOT_PROTO_VER_MINOR 0

/* -------------------------------------------------------------------------- */
/* STM32L452RE Flash geometry                                                 */
/* -------------------------------------------------------------------------- */
#define FLASH_BASE_ADDR      0x08000000UL
#define BOOT_FLASH_PAGE_SIZE      0x800UL        /* 2 KB per page on STM32L452 */
#define FLASH_TOTAL_SIZE     0x80000UL      /* 512 KB total Flash */

/* Memory partition (matches STM32L452RETX_FLASH.ld and PROTOCOL.md) */
#define BOOTLOADER_ADDR      0x08000000UL
#define BOOTLOADER_SIZE      0x10000UL      /* 64 KB */

#define SLOT_A_ADDR          0x08010000UL
#define SLOT_A_SIZE          0x30000UL      /* 192 KB */
#define SLOT_A_END           (SLOT_A_ADDR + SLOT_A_SIZE - 1UL)

#define SLOT_B_ADDR          0x08040000UL
#define SLOT_B_SIZE          0x38000UL      /* 224 KB (reserved Phase 2) */
#define SLOT_B_END           (SLOT_B_ADDR + SLOT_B_SIZE - 1UL)

#define META_ADDR            0x08078000UL
#define META_SIZE            0x8000UL       /* 32 KB (reserved Phase 2/3) */

/* RAM geometry */
#define RAM_BASE_ADDR        0x20000000UL
#define RAM_SIZE             0x20000UL      /* 128 KB */
#define SRAM2_BASE_ADDR      0x10000000UL
#define BOOT_SRAM2_SIZE           0x8000UL       /* 32 KB */

/* -------------------------------------------------------------------------- */
/* Slot identifiers                                                           */
/* -------------------------------------------------------------------------- */
#define SLOT_A               0U
#define SLOT_B               1U
#define SLOT_NONE            0xFFU
#define SLOT_ACTIVE          0xFFU          /* sentinel: use metadata active slot */

/* -------------------------------------------------------------------------- */
/* Timing, UART, and protocol limits                                          */
/* -------------------------------------------------------------------------- */
#define BOOT_UART_BAUDRATE   115200U
#define BOOT_BOOT_WINDOW_MS  500U           /* wait window after reset */
#define BOOT_INACTIVITY_MS   10000U         /* abort download if idle this long */
#define BOOT_MAX_PAYLOAD     256U           /* max frame payload bytes */

/* -------------------------------------------------------------------------- */
/* Hardware pin aliases                                                       */
/* -------------------------------------------------------------------------- */
// #define BOOT_BUTTON_PORT     GPIOC
// #define BOOT_BUTTON_PIN      GPIO_PIN_13
// #define BOOT_LED_PORT        GPIOA
// #define BOOT_LED_PIN         GPIO_PIN_5

/* -------------------------------------------------------------------------- */
/* Helper inline functions / macros                                           */
/* -------------------------------------------------------------------------- */
static inline uint32_t boot_slot_base(uint8_t slot)
{
    return (slot == SLOT_B) ? SLOT_B_ADDR : SLOT_A_ADDR;
}

static inline uint32_t boot_slot_size(uint8_t slot)
{
    return (slot == SLOT_B) ? SLOT_B_SIZE : SLOT_A_SIZE;
}

static inline uint8_t boot_slot_is_valid(uint8_t slot)
{
    return (slot == SLOT_A || slot == SLOT_B) ? 1U : 0U;
}

#ifdef __cplusplus
}
#endif

#endif /* BOOT_CONFIG_H */
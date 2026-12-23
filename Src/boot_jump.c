#include "boot_jump.h"
#include "boot_flash.h"
#include "stm32l4xx_hal.h"

typedef void (*pFunction)(void);

int boot_jump_to_addr(uint32_t app_base)
{
    /* Read initial MSP and Reset handler from vector table */
    uint32_t app_msp   = *(volatile uint32_t *)app_base;
    uint32_t app_reset = *(volatile uint32_t *)(app_base + 4U);

    /* Sanity checks */
    if (app_msp < RAM_BASE_ADDR || app_msp > (RAM_BASE_ADDR + RAM_SIZE)) {
        return -1;
    }
    if (app_reset < app_base ||
        app_reset >= app_base + boot_slot_size(
            (app_base == SLOT_B_ADDR) ? SLOT_B : SLOT_A)) {
        return -1;
    }
    if (app_msp == 0xFFFFFFFFUL || app_reset == 0xFFFFFFFFUL) {
        return -1;
    }

    /* Disable interrupts and de-initialize HAL/peripherals */
    __disable_irq();
    HAL_RCC_DeInit();
    HAL_DeInit();

    /* Stop SysTick and clear pending interrupts */
    SysTick->CTRL = 0;
    SysTick->LOAD = 0;
    SysTick->VAL  = 0;
    for (uint32_t i = 0; i < 8U; i++) {
        NVIC->ICER[i] = 0xFFFFFFFFUL;
        NVIC->ICPR[i] = 0xFFFFFFFFUL;
    }

    /* Remap vector table to application */
    SCB->VTOR = app_base;

    /* Data and instruction synchronization barriers */
    __DSB();
    __ISB();

    /* Set main stack pointer and jump */
    __set_MSP(app_msp);
    __enable_irq();

    pFunction jump_to_app = (pFunction)app_reset;
    jump_to_app();

    /* Should never return */
    while (1) { }
}

int boot_jump_to_slot(uint8_t slot)
{
    if (!boot_slot_is_valid(slot)) return -1;
    if (!boot_flash_is_app_valid(slot)) return -1;
    return boot_jump_to_addr(boot_slot_base(slot));
}
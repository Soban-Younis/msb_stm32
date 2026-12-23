#include "main.h"
#include "boot_config.h"
#include "boot_protocol.h"
#include "boot_state.h"
#include "boot_flash.h"
#include "boot_jump.h"
#include "boot_uart.h"
#include "boot_log.h"

static BootState g_boot_state;

void Error_Handler(void);
static void SystemClock_Config(void);
static void GPIO_Init(void);

int main(void)
{
    HAL_Init();
    SystemClock_Config();
    GPIO_Init();

    boot_uart_init();
    boot_log_init();

    boot_log_info("BOOT: start v%d.%d.%d (proto %d.%d)",
                  BOOT_VERSION_MAJOR, BOOT_VERSION_MINOR, BOOT_VERSION_PATCH,
                  BOOT_PROTO_VER_MAJOR, BOOT_PROTO_VER_MINOR);

    if (!boot_flash_init()) {
        boot_log_error("BOOT: flash init failed");
        Error_Handler();
    }

    BootFlashOps flash_ops = boot_flash_ops();
    BootUartOps  uart_ops  = boot_uart_ops();
    BootLogOps   log_ops   = boot_log_ops();

    boot_state_init(&g_boot_state, &flash_ops, &uart_ops, &log_ops);
    g_boot_state.boot_window_start_ms = HAL_GetTick();

    if (boot_uart_button_pressed()) {
        boot_state_force_wait(&g_boot_state);
        boot_log_info("BOOT: button held, recovery mode");
    }

    while (1) {
        uint8_t byte = 0;
        int got = boot_uart_read_byte(&byte, 10);

        if (got > 0) {
            boot_state_feed_byte(&g_boot_state, byte, HAL_GetTick());
        } else {
            boot_state_tick(&g_boot_state, HAL_GetTick());
        }

        if (boot_state_should_jump(&g_boot_state)) {
            uint8_t slot = boot_state_jump_slot(&g_boot_state);
            boot_uart_flush();
            boot_log_info("BOOT: jumping to slot %u", (unsigned)slot);
            boot_jump_to_slot(slot);
        }

        if (boot_state_should_reboot(&g_boot_state)) {
            boot_uart_flush();
            NVIC_SystemReset();
        }
    }
}

static void SystemClock_Config(void)
{
    RCC_OscInitTypeDef RCC_OscInitStruct = {0};
    RCC_ClkInitTypeDef RCC_ClkInitStruct = {0};

    RCC_OscInitStruct.OscillatorType      = RCC_OSCILLATORTYPE_MSI;
    RCC_OscInitStruct.MSIState            = RCC_MSI_ON;
    RCC_OscInitStruct.MSIClockRange       = RCC_MSIRANGE_6;
    RCC_OscInitStruct.MSICalibrationValue = RCC_MSICALIBRATION_DEFAULT;
    RCC_OscInitStruct.PLL.PLLState        = RCC_PLL_ON;
    RCC_OscInitStruct.PLL.PLLSource       = RCC_PLLSOURCE_MSI;
    RCC_OscInitStruct.PLL.PLLM            = 1;
    RCC_OscInitStruct.PLL.PLLN            = 40;
    RCC_OscInitStruct.PLL.PLLR            = 2;
    RCC_OscInitStruct.PLL.PLLP            = 7;
    RCC_OscInitStruct.PLL.PLLQ            = 4;
    if (HAL_RCC_OscConfig(&RCC_OscInitStruct) != HAL_OK) {
        Error_Handler();
    }

    RCC_ClkInitStruct.ClockType      = RCC_CLOCKTYPE_SYSCLK | RCC_CLOCKTYPE_HCLK |
                                       RCC_CLOCKTYPE_PCLK1  | RCC_CLOCKTYPE_PCLK2;
    RCC_ClkInitStruct.SYSCLKSource   = RCC_SYSCLKSOURCE_PLLCLK;
    RCC_ClkInitStruct.AHBCLKDivider  = RCC_SYSCLK_DIV1;
    RCC_ClkInitStruct.APB1CLKDivider = RCC_HCLK_DIV1;
    RCC_ClkInitStruct.APB2CLKDivider = RCC_HCLK_DIV1;
    if (HAL_RCC_ClockConfig(&RCC_ClkInitStruct, FLASH_LATENCY_4) != HAL_OK) {
        Error_Handler();
    }
}

static void GPIO_Init(void)
{
    GPIO_InitTypeDef GPIO_InitStruct = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_GPIOC_CLK_ENABLE();

    HAL_GPIO_WritePin(LED2_GPIO_PORT, LED2_PIN, GPIO_PIN_RESET);
    GPIO_InitStruct.Pin   = LED2_PIN;
    GPIO_InitStruct.Mode  = GPIO_MODE_OUTPUT_PP;
    GPIO_InitStruct.Pull  = GPIO_NOPULL;
    GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_LOW;
    HAL_GPIO_Init(LED2_GPIO_PORT, &GPIO_InitStruct);

    GPIO_InitStruct.Pin  = USER_BUTTON_PIN;
    GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
    GPIO_InitStruct.Pull = GPIO_PULLUP;
    HAL_GPIO_Init(USER_BUTTON_GPIO_PORT, &GPIO_InitStruct);
}

void Error_Handler(void)
{
    __disable_irq();
    while (1) {
        HAL_GPIO_TogglePin(LED2_GPIO_PORT, LED2_PIN);
        for (volatile uint32_t i = 0; i < 400000; i++) { __NOP(); }
    }
}
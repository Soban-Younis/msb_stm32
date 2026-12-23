#include "boot_uart.h"
#include "boot_protocol.h"
#include <string.h>

static UART_HandleTypeDef s_uart;

void boot_uart_init(void)
{
    GPIO_InitTypeDef gpio = {0};

    __HAL_RCC_GPIOA_CLK_ENABLE();
    __HAL_RCC_USART2_CLK_ENABLE();

    /* PA2 = USART2_TX, PA3 = USART2_RX */
    gpio.Pin       = GPIO_PIN_2 | GPIO_PIN_3;
    gpio.Mode      = GPIO_MODE_AF_PP;
    gpio.Pull      = GPIO_PULLUP;
    gpio.Speed     = GPIO_SPEED_FREQ_VERY_HIGH;
    gpio.Alternate = GPIO_AF7_USART2;
    HAL_GPIO_Init(GPIOA, &gpio);

    s_uart.Instance          = USART2;
    s_uart.Init.BaudRate     = BOOT_UART_BAUDRATE;
    s_uart.Init.WordLength   = UART_WORDLENGTH_8B;
    s_uart.Init.StopBits     = UART_STOPBITS_1;
    s_uart.Init.Parity       = UART_PARITY_NONE;
    s_uart.Init.Mode         = UART_MODE_TX_RX;
    s_uart.Init.HwFlowCtl    = UART_HWCONTROL_NONE;
    s_uart.Init.OverSampling = UART_OVERSAMPLING_16;

    if (HAL_UART_Init(&s_uart) != HAL_OK) {
        Error_Handler();
    }
}

UART_HandleTypeDef *boot_uart_handle(void)
{
    return &s_uart;
}

int boot_uart_read_byte(uint8_t *out_byte, uint32_t timeout_ms)
{
    if (!out_byte) return -1;

    HAL_StatusTypeDef st = HAL_UART_Receive(&s_uart, out_byte, 1, timeout_ms);
    if (st == HAL_OK) return 1;
    if (st == HAL_TIMEOUT) return 0;
    return -1;
}

void boot_uart_write(const uint8_t *data, uint16_t len)
{
    if (!data || len == 0) return;
    HAL_UART_Transmit(&s_uart, (uint8_t *)data, len, HAL_MAX_DELAY);
}

void boot_uart_flush(void)
{
    /* Wait for TC (transmission complete) flag, bounded */
    uint32_t start = HAL_GetTick();
    while (__HAL_UART_GET_FLAG(&s_uart, UART_FLAG_TC) == RESET) {
        if ((HAL_GetTick() - start) > 10U) break;
    }
}

int boot_uart_button_pressed(void)
{
    /* PC13 active low: pressed = 0 */
    return (HAL_GPIO_ReadPin(USER_BUTTON_GPIO_PORT, USER_BUTTON_PIN) == GPIO_PIN_RESET) ? 1 : 0;
}

/* Protocol send adapter: encodes frame and writes to UART */
static int ops_send_frame(uint8_t cmd, uint8_t seq, const uint8_t *payload, uint16_t len)
{
    uint8_t buf[BOOT_FRAME_MAX_SIZE];
    uint16_t n = boot_frame_encode(cmd, seq, payload, len, buf, sizeof(buf));
    if (n == 0) return -1;
    boot_uart_write(buf, n);
    return 0;
}

static void ops_flush(void)
{
    boot_uart_flush();
}

BootUartOps boot_uart_ops(void)
{
    BootUartOps ops;
    ops.send_frame = ops_send_frame;
    ops.flush      = ops_flush;
    return ops;
}
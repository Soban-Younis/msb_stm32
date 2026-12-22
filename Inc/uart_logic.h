#ifndef UART_LOGIC_H
#define UART_LOGIC_H

#include <stdint.h>

#define UART_LINE_MAX 128

typedef struct {
    char     buf[UART_LINE_MAX];
    uint16_t idx;
} UartLineBuffer;

#ifdef __cplusplus
extern "C" {
#endif

void uart_line_init(UartLineBuffer *lb);
int  uart_line_feed(UartLineBuffer *lb, uint8_t byte, char *out_line, uint16_t out_len);

#ifdef __cplusplus
}
#endif
#endif
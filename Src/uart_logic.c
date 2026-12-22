#include "uart_logic.h"
#include <string.h>

void uart_line_init(UartLineBuffer *lb) {
    lb->idx = 0;
    lb->buf[0] = '\0';
}

int uart_line_feed(UartLineBuffer *lb, uint8_t byte, char *out_line, uint16_t out_len) {
    if (byte == '\r' || byte == '\n') {
        if (lb->idx > 0) {
            lb->buf[lb->idx] = '\0';
            if (out_line && out_len > 0) {
                strncpy(out_line, lb->buf, out_len - 1);
                out_line[out_len - 1] = '\0';
            }
            lb->idx = 0;
            return 1;
        }
        return 0;
    }
    if (lb->idx < UART_LINE_MAX - 1) {
        lb->buf[lb->idx++] = (char)byte;
    }
    return 0;
}
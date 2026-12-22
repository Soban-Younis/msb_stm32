#include "unity.h"
#include "uart_logic.h"
#include <string.h>

static UartLineBuffer lb;
static char line[UART_LINE_MAX];

void setUp(void)    { uart_line_init(&lb); memset(line, 0, sizeof(line)); }
void tearDown(void) { }

void test_single_char_no_newline(void) {
    TEST_ASSERT_EQUAL_INT(0, uart_line_feed(&lb, 'h', line, sizeof(line)));
    TEST_ASSERT_EQUAL_INT(0, uart_line_feed(&lb, 'i', line, sizeof(line)));
    TEST_ASSERT_EQUAL_STRING("", line);
}

void test_line_ready_on_newline(void) {
    uart_line_feed(&lb, 'h', line, sizeof(line));
    uart_line_feed(&lb, 'e', line, sizeof(line));
    uart_line_feed(&lb, 'l', line, sizeof(line));
    uart_line_feed(&lb, 'l', line, sizeof(line));
    uart_line_feed(&lb, 'o', line, sizeof(line));
    int ready = uart_line_feed(&lb, '\r', line, sizeof(line));
    TEST_ASSERT_EQUAL_INT(1, ready);
    TEST_ASSERT_EQUAL_STRING("hello", line);
}

void test_lf_also_terminates(void) {
    uart_line_feed(&lb, 'o', line, sizeof(line));
    uart_line_feed(&lb, 'k', line, sizeof(line));
    TEST_ASSERT_EQUAL_INT(1, uart_line_feed(&lb, '\n', line, sizeof(line)));
    TEST_ASSERT_EQUAL_STRING("ok", line);
}

void test_crlf_does_not_produce_empty_line(void) {
    uart_line_feed(&lb, 'a', line, sizeof(line));
    TEST_ASSERT_EQUAL_INT(1, uart_line_feed(&lb, '\r', line, sizeof(line)));
    TEST_ASSERT_EQUAL_STRING("a", line);
    TEST_ASSERT_EQUAL_INT(0, uart_line_feed(&lb, '\n', line, sizeof(line))); // CRLF second char ignored
}

void test_buffer_reset_after_line(void) {
    uart_line_feed(&lb, 'x', line, sizeof(line));
    uart_line_feed(&lb, '\r', line, sizeof(line));
    uart_line_feed(&lb, 'y', line, sizeof(line));
    TEST_ASSERT_EQUAL_INT(1, uart_line_feed(&lb, '\r', line, sizeof(line)));
    TEST_ASSERT_EQUAL_STRING("y", line);
}

void test_overflow_truncates_safely(void) {
    for (int i = 0; i < UART_LINE_MAX + 10; i++) {
        uart_line_feed(&lb, 'A', line, sizeof(line));
    }
    TEST_ASSERT_EQUAL_INT(1, uart_line_feed(&lb, '\r', line, sizeof(line)));
    TEST_ASSERT_EQUAL_INT(UART_LINE_MAX - 1, (int)strlen(line));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_single_char_no_newline);
    RUN_TEST(test_line_ready_on_newline);
    RUN_TEST(test_lf_also_terminates);
    RUN_TEST(test_crlf_does_not_produce_empty_line);
    RUN_TEST(test_buffer_reset_after_line);
    RUN_TEST(test_overflow_truncates_safely);
    return UNITY_END();
}
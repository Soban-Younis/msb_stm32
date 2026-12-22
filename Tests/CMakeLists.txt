add_executable(test_uart_logic
    test_uart_logic.c
    ${CMAKE_SOURCE_DIR}/Src/uart_logic.c
)

target_include_directories(test_uart_logic PRIVATE
    ${CMAKE_SOURCE_DIR}/Inc
    ${CMAKE_SOURCE_DIR}/Common/Unity
)

target_link_libraries(test_uart_logic PRIVATE UnityLib)

add_test(NAME UartLogicTests COMMAND test_uart_logic)
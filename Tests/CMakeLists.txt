add_executable(test_boot_protocol
    test_boot_protocol.c
    ${CMAKE_SOURCE_DIR}/Src/boot_protocol.c
)
target_include_directories(test_boot_protocol PRIVATE
    ${CMAKE_SOURCE_DIR}/Inc
    ${CMAKE_SOURCE_DIR}/Common/Unity
)
target_link_libraries(test_boot_protocol PRIVATE UnityLib)
add_test(NAME BootProtocolTests COMMAND test_boot_protocol)

add_executable(test_boot_state
    test_boot_state.c
    ${CMAKE_SOURCE_DIR}/Src/boot_protocol.c
    ${CMAKE_SOURCE_DIR}/Src/boot_state.c
)
target_include_directories(test_boot_state PRIVATE
    ${CMAKE_SOURCE_DIR}/Inc
    ${CMAKE_SOURCE_DIR}/Common/Unity
)
target_link_libraries(test_boot_state PRIVATE UnityLib)
add_test(NAME BootStateTests COMMAND test_boot_state)

add_executable(test_boot_flash
    test_boot_flash.c
    ${CMAKE_SOURCE_DIR}/Src/boot_protocol.c
)
target_include_directories(test_boot_flash PRIVATE
    ${CMAKE_SOURCE_DIR}/Inc
    ${CMAKE_SOURCE_DIR}/Common/Unity
)
target_link_libraries(test_boot_flash PRIVATE UnityLib)
add_test(NAME BootFlashTests COMMAND test_boot_flash)
# Add sources to executable/library
target_sources(${PROJECT_NAME} PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/readme.txt"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/BSP/STM32L4xx_Nucleo/stm32l4xx_nucleo.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/system_stm32l4xx.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_cortex.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_dma.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_flash.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_flash_ex.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_flash_ramfunc.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_gpio.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_pwr.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_pwr_ex.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_rcc.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_rcc_ex.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_uart.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Src/stm32l4xx_hal_uart_ex.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Example/Startup/startup_stm32l452retx.s"

    # Bootloader application sources
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/main.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_protocol.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_state.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_flash.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_jump.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_uart.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Src/boot_log.cpp"

    "${CMAKE_CURRENT_SOURCE_DIR}/Src/stm32l4xx_it.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Example/User/syscalls.c"
    "${CMAKE_CURRENT_SOURCE_DIR}/Example/User/sysmem.c"
)

configure_file("${CMAKE_CURRENT_SOURCE_DIR}/STM32L452RETX_FLASH.ld" "${CMAKE_CURRENT_BINARY_DIR}" COPYONLY)

set_target_properties(${PROJECT_NAME} PROPERTIES LINK_DEPENDS "${CMAKE_CURRENT_BINARY_DIR}/STM32L452RETX_FLASH.ld")
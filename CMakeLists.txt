cmake_minimum_required(VERSION 3.20)

# ---- Host unit-test switch ----
option(BUILD_TESTS "Build host unit tests with Unity" OFF)

if(BUILD_TESTS)
    project(UART_TwoBoards_ComPolling_Tests C CXX)
    enable_testing()
    include(CTest)

    add_subdirectory(Common/Unity)
    add_subdirectory(Tests)

    return()   # skip all STM32 firmware build logic below
endif()

# Enable compile command to ease indexing with e.g. clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS TRUE)

# Set target definition variables required by the toolchain file
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/target.cmake)

# Set the toolchain file for cross-compilation
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/gcc-arm-none-eabi.cmake)

# Project definition
project(UART_TwoBoards_ComPolling)

# Enable CMake support for ASM and C/CPP languages
enable_language(C CXX ASM)

set(PROJECT_NAME UART_TwoBoards_ComPolling)

# Create an executable object type
add_executable(${PROJECT_NAME} ${SOURCES} ${LINKER_SCRIPT})

# Add ChronoLog
add_subdirectory(Common/ChronoLog)
# Add main project header path to ChronoLog
target_include_directories(ChronoLog PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}/Core/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/STM32L4xx_HAL_Driver/Inc
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Device/ST/STM32L4xx/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/CMSIS/Include
    ${CMAKE_CURRENT_SOURCE_DIR}/Drivers/BSP/STM32L4xx_Nucleo
)

target_compile_definitions(ChronoLog PRIVATE
    STM32L452xx
    USE_HAL_DRIVER
)
target_link_libraries(${PROJECT_NAME} ChronoLog)

# Include additional CMake files for flags, components, and files
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/flags.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/components.cmake)
include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/files.cmake)

# Add sources to executable/library
target_sources(${PROJECT_NAME} PRIVATE
  # User defined sources
)

# Add include directories
target_include_directories(${PROJECT_NAME} PRIVATE
  # User defined include directories
)

# Compiler options
target_compile_options(ChronoLog PRIVATE
    -mcpu=cortex-m4
    -mfpu=fpv4-sp-d16
    -mfloat-abi=hard
    -mthumb
)

# Add additional defined symbols
target_compile_definitions(${PROJECT_NAME} PRIVATE
    STM32L452xx
    USE_HAL_DRIVER
)

# Linker options
target_link_options(${PROJECT_NAME} PRIVATE 
  # User defined linker options
)

# Add additional linker search directories
target_link_directories(${PROJECT_NAME} PRIVATE
  # Add additional linker search directories here
)

# Add additional linker libraries
target_link_libraries(${PROJECT_NAME} PRIVATE
  # Add additional linker libraries here
)

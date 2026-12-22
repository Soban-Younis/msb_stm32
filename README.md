# Minimal Secure Bootloader (STM32L452RE)

UART bootloader for the NUCLEO-L452RE. Receives raw `.bin` images over the ST-Link Virtual COM Port (USART2), programs internal flash, and jumps to the application.

- **Phase 1**: Single-image bootloader
- **Phase 2**: Dual-image A/B slots
- **Phase 3**: Signature verification and flash protection

## Memory Layout

| Region     | Address                   | Size   |
|------------|---------------------------|--------|
| Bootloader | `0x08000000 - 0x08007FFF` | 32 KB  |
| Slot A     | `0x08008000 - 0x0803FFFF` | 224 KB |
| Slot B     | `0x08040000 - 0x08077FFF` | 224 KB |
| Metadata   | `0x08078000 - 0x0807FFFF` | 32 KB  |

Phase 1 uses Bootloader + Slot A. Slot B and Metadata are reserved.

## UART Protocol

Frame format, commands, and state machine are defined in [PROTOCOL.md](Docs/PROTOCOL.md).

- Serial: `115200 8N1`
- Port: `/dev/ttyACM0` (ST-Link Virtual COM Port, USART2 PA2/PA3)

## Build

Firmware build (Docker, ARM GCC):

```bash
docker run --rm -u $(id -u):$(id -g) -v $(pwd):/workspace -w /workspace \
  uoohyo/stm32-cmake:latest \
  bash -c "cmake --preset Release && cmake --build --preset Release"
```

Host unit tests (Unity):

```bash
cmake -S . -B build/tests -DBUILD_TESTS=ON
cmake --build build/tests
ctest --test-dir build/tests --output-on-failure
```

## Flash

Flash bootloader via ST-Link (erases whole chip):

```bash
cube programmer -c port=SWD -e all -w build/Release/msb_stm32.elf -hardRst
```

Send application image over UART (while bootloader is running):

```bash
python3 Scripts/bootloader_flash.py flash app.bin --slot a
```

Enter bootloader on reset:
- Hold user button (PC13) during reset, or
- Send `REBOOT` command via UART, or
- Do nothing for 500 ms — bootloader jumps to a valid app if present

## Development Flashing Workflow

Typical iteration cycle:

```bash
# 1. Build bootloader
docker run --rm -u $(id -u):$(id -g) -v $(pwd):/workspace -w /workspace \
  uoohyo/stm32-cmake:latest \
  bash -c "cmake --preset Release && cmake --build --preset Release"

# 2. Flash bootloader via SWD (erases chip)
cube programmer -c port=SWD -e all -w build/Release/msb_stm32.elf -hardRst

# 3. Immediately send app image over UART (bootloader is in 500 ms wait window)
python3 Scripts/bootloader_flash.py flash app.bin --slot a
```

## Repository Structure

- `Src/`, `Inc/` — bootloader firmware
- `Common/Unity/` — unit test framework
- `Common/ChronoLog/` — submodule, logging (not used in bootloader release)
- `Tests/` — Unity test cases
- `Scripts/` — host flashing script and UART test tool
- `PROTOCOL.md` — wire protocol specification

## Hardware

- NUCLEO-L452RE (STM32L452RET6, 512 KB flash, 128 KB RAM)
- ST-Link on board for SWD flashing and UART VCP
- User button on PC13 (active low)

## License

Apache 2.0.
set shell := ["bash", "-c"]

arm_bin := "/home/muhammad-soban-younis/.local/share/stm32cube/bundles/gnu-tools-for-stm32/15.3.1+st.1/bin"
cmake_bin := "/usr/bin/cmake"
port := env("PORT", "/dev/ttyACM0")

default:
    @just --list

build:
    PATH="{{arm_bin}}:{{env_var_or_default('PATH', '/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin')}}" {{cmake_bin}} --preset Release
    PATH="{{arm_bin}}:{{env_var_or_default('PATH', '/usr/local/sbin:/usr/local/bin:/usr/sbin:/usr/bin:/sbin:/bin')}}" {{cmake_bin}} --build --preset Release

clean:
    rm -rf build

test:
    rm -rf build/tests
    {{cmake_bin}} -S . -B build/tests -DBUILD_TESTS=ON
    {{cmake_bin}} --build build/tests
    {{cmake_bin}} -E chdir build/tests ctest --output-on-failure

flash-bootloader: build
    cube programmer -c port=SWD -e all -w build/Release/msb_stm32.elf -hardRst

flash-app bin:
    python3 Scripts/programmer.py --port {{port}} flash "{{bin}}" --slot a

flash-all bin: flash-bootloader
    sleep 0.3
    python3 Scripts/programmer.py --port {{port}} flash "{{bin}}" --slot a

# Flash app binary into Slot A (default: App_Binaries/app.bin)
fa1 bin="App_Binaries/app.bin":
    python3 Scripts/programmer.py --port {{port}} flash "{{bin}}" --slot a

ping:
    python3 Scripts/programmer.py --port {{port}} ping

info:
    python3 Scripts/programmer.py --port {{port}} info

erase-a:
    python3 Scripts/programmer.py --port {{port}} erase --slot a

jump:
    python3 Scripts/programmer.py --port {{port}} jump --slot a

reboot:
    python3 Scripts/programmer.py --port {{port}} reboot

listen:
    python3 Scripts/programmer.py --port {{port}} listen

objcopy elf bin:
    PATH="{{arm_bin}}:{{env_var_or_default('PATH', '/usr/bin')}}" arm-none-eabi-objcopy -O binary "{{elf}}" "{{bin}}"
cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(rp2350b_wav_reader C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# Build FatFs + SD SPI driver from lib/no-OS-FatFS
add_subdirectory(lib/no-OS-FatFS/src build_fatfs)

add_executable(rp2350b_wav_reader
    main.c
    hw_config.c
)

target_link_libraries(rp2350b_wav_reader
    pico_stdlib
    hardware_spi
    FatFs_SPI
)

pico_enable_stdio_usb(rp2350b_wav_reader 1)
pico_enable_stdio_uart(rp2350b_wav_reader 0)

pico_add_extra_outputs(rp2350b_wav_reader)
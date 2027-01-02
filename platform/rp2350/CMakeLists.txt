# ESP32-QL, the RP2350 port (Waveshare RP2350-PiZero): the emulator's own
# sources (src/, the QL's core, the PC port's ESP32 headers and keyboard) on
# the pico-sdk, with the DVI (PicoDVI's libdvi, modified), the USB keyboard
# (TinyUSB's host on Pico-PIO-USB) and the microSD card (FatFs).
#
#   cmake -S platform/rp2350 -B build-rp2350 -DPICO_SDK_PATH=<pico-sdk 2.1+> [-DQL_ROMS_DIR=<dir>]
#   (the keyboard on the board's native USB-C; -DQL_USB_PIO=ON -DPICO_PIO_USB_PATH=<Pico-PIO-USB
#   0.6.1>: on its PIO-USB port instead)
#   cmake --build build-rp2350          -> esp32-ql.uf2
cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD waveshare_rp2350_pizero)
set(PICO_BOARD_HEADER_DIRS ${CMAKE_CURRENT_LIST_DIR}/boards)
set(PICO_PLATFORM rp2350-arm-s)

include(pico_sdk_import.cmake)
project(ESP32-QL-RP2350 C CXX ASM)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
pico_sdk_init()

option(QL_USB_PIO "The keyboard on the PIO-USB port (else the native USB-C)" OFF)
if(QL_USB_PIO AND NOT PICO_PIO_USB_PATH)
    message(FATAL_ERROR "PICO_PIO_USB_PATH: Pico-PIO-USB's folder (github.com/sekigon-gonnoc/Pico-PIO-USB, 0.6.1)")
endif()

set(ROOT ${CMAKE_CURRENT_LIST_DIR}/../..)
set(PC ${ROOT}/platform/pc)
set(CORE ${ROOT}/components/qlcore)

file(GLOB APP_SRCS ${ROOT}/src/*.cpp ${ROOT}/src/miniz/*.c)
set(CORE_SRCS ${CORE}/ql_core.c ${CORE}/ql_cart_host.c ${CORE}/ql_windev.c ${CORE}/ql_mdv.c ${CORE}/zx8301.c
              ${CORE}/zx8302.c ${CORE}/m68k_tables.c ${CORE}/m68k/m68kcpu.c ${CORE}/m68k/m68kops.c
              ${CORE}/m68k/m68kopac.c ${CORE}/m68k/m68kopdm.c ${CORE}/m68k/m68kopnz.c ${CORE}/mcs48/mcs48.c)
set(RP_SRCS rp_main.cpp rp_rtos.cpp rp_audio.c rp_usb.cpp rp_dvi.cpp rp_fs.c rp_sd.c ${PC}/pc_keyboard.cpp
            libdvi/dvi.c libdvi/dvi_serialiser.c libdvi/dvi_timing.c
            fatfs/ff.c fatfs/ffunicode.c)
if(QL_USB_PIO)
    list(APPEND RP_SRCS ${PICO_PIO_USB_PATH}/src/pio_usb.c ${PICO_PIO_USB_PATH}/src/pio_usb_host.c
         ${PICO_PIO_USB_PATH}/src/pio_usb_device.c ${PICO_PIO_USB_PATH}/src/usb_crc.c
         ${PICO_TINYUSB_PATH}/src/portable/raspberrypi/pio_usb/hcd_pio_usb.c)
endif()

if(QL_ROMS_DIR)
    set(roms_c ${CMAKE_BINARY_DIR}/ql_builtin_roms.c)
    find_package(Python3 REQUIRED COMPONENTS Interpreter)
    execute_process(COMMAND ${Python3_EXECUTABLE} ${ROOT}/tools/gen_builtin_roms.py ${QL_ROMS_DIR} ${roms_c}
                    RESULT_VARIABLE roms_rc)
    if(NOT roms_rc EQUAL 0)
        message(FATAL_ERROR "QL_ROMS_DIR: no QL ROMs in ${QL_ROMS_DIR}")
    endif()
    list(APPEND RP_SRCS ${roms_c})
endif()

add_executable(esp32-ql ${RP_SRCS} ${APP_SRCS} ${CORE_SRCS})

pico_generate_pio_header(esp32-ql ${CMAKE_CURRENT_LIST_DIR}/libdvi/dvi_serialiser.pio)
if(QL_USB_PIO)
    pico_generate_pio_header(esp32-ql ${PICO_PIO_USB_PATH}/src/usb_tx.pio)
    pico_generate_pio_header(esp32-ql ${PICO_PIO_USB_PATH}/src/usb_rx.pio)
    target_include_directories(esp32-ql PRIVATE ${PICO_PIO_USB_PATH}/src)
    target_compile_definitions(esp32-ql PRIVATE QL_USB_PIO=1)
endif()

# the headers: this port's, then the PC port's ESP32 ones, the emulator's
target_include_directories(esp32-ql PRIVATE
    ${CMAKE_CURRENT_LIST_DIR} ${CMAKE_CURRENT_LIST_DIR}/shim ${PC}/shim
    ${ROOT}/include ${ROOT}/src ${CORE} ${CORE}/m68k ${CORE}/mcs48
    ${CMAKE_CURRENT_LIST_DIR}/libdvi ${CMAKE_CURRENT_LIST_DIR}/fatfs)

target_compile_definitions(esp32-ql PRIVATE
    M68K_FLASH_TABLES
    DVI_VERTICAL_REPEAT=1 DVI_N_TMDS_BUFFERS=3 DVI_SYMBOLS_PER_WORD=2
    PICO_STDIO_USB=0 PICO_STDIO_UART=1
    $<$<BOOL:${QL_ROMS_DIR}>:QL_BUILTIN_ROMS=1>)
target_compile_options(esp32-ql PRIVATE
    "$<$<COMPILE_LANGUAGE:C,CXX>:SHELL:-include ${CMAKE_CURRENT_LIST_DIR}/rp_compat.h>"
    $<$<COMPILE_LANGUAGE:C,CXX>:-O2> $<$<COMPILE_LANGUAGE:C,CXX>:-w>)

target_link_libraries(esp32-ql PRIVATE
    pico_stdlib pico_multicore pico_util
    hardware_dma hardware_pio hardware_pwm hardware_spi hardware_vreg hardware_clocks hardware_irq hardware_watchdog
    tinyusb_host)

# core 1 (the DVI) runs from RAM only: no loops turned into memcpy / memset calls (in flash)
set_source_files_properties(rp_dvi.cpp PROPERTIES COMPILE_OPTIONS "-fno-tree-loop-distribute-patterns")

pico_enable_stdio_uart(esp32-ql 1)
pico_enable_stdio_usb(esp32-ql 0)
pico_add_extra_outputs(esp32-ql)

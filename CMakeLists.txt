cmake_minimum_required(VERSION 3.13)

set(PICO_BOARD pico2 CACHE STRING "Pico SDK board")
set(SWD_CLK_PIN 0 CACHE STRING "SWCLK GPIO (SWDIO uses the next GPIO)")
set(TARGET_POWER_PIN 2 CACHE STRING "GPIO that directly powers the target")

if(NOT PICO_SDK_PATH)
    set(PICO_SDK_PATH "$ENV{PICO_SDK_PATH}")
endif()
include("${PICO_SDK_PATH}/external/pico_sdk_import.cmake")
project(swd_helper C CXX ASM)
set(CMAKE_C_STANDARD 11)
pico_sdk_init()

if(PICO_BOARD STREQUAL "pico2_w" AND NOT TARGET pico_cyw43_driver)
    message(FATAL_ERROR "Pico 2 W requires the Pico SDK cyw43-driver submodule")
endif()

add_executable(swd_helper main.c swd_decoder.c)
target_compile_definitions(swd_helper PRIVATE
    SWD_CLK_PIN=${SWD_CLK_PIN}
    TARGET_POWER_PIN=${TARGET_POWER_PIN}
)
pico_generate_pio_header(swd_helper "${CMAKE_CURRENT_LIST_DIR}/swd_capture.pio")
target_link_libraries(swd_helper PRIVATE pico_stdlib hardware_pio pico_status_led)
pico_enable_stdio_uart(swd_helper 0)
pico_enable_stdio_usb(swd_helper 0)
pico_add_extra_outputs(swd_helper)

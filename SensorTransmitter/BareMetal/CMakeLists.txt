cmake_minimum_required(VERSION 3.13)

include(pico_sdk_import.cmake)

project(pico_nrf_project C CXX ASM)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

add_executable(pico_nrf_project
    main.cpp
)

target_link_libraries(pico_nrf_project
    pico_stdlib
    hardware_spi
    hardware_gpio
    pico_multicore
    hardware_sync
)

pico_add_extra_outputs(pico_nrf_project)
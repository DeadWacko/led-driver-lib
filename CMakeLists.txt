cmake_minimum_required(VERSION 3.13)

# Подключаем SDK
include(pico_sdk_import.cmake)

project(led_demo_project C CXX)
set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)

pico_sdk_init()

# --- 1. Библиотека LedLib ---
add_library(ledlib STATIC src/ledlib.c)
target_include_directories(ledlib PUBLIC include)
target_link_libraries(ledlib pico_stdlib)

# --- 2. Наш пример (main.c) ---
# ВАЖНО: Указываем путь к examples/main.c
add_executable(led_demo examples/main.c)

# --- 3. Связываем их ---
target_link_libraries(led_demo pico_stdlib ledlib)

# Включаем USB вывод
pico_enable_stdio_usb(led_demo 1)
pico_enable_stdio_uart(led_demo 0)

# Генерируем файл прошивки
pico_add_extra_outputs(led_demo)
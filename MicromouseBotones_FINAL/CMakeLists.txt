# == DO NOT EDIT THE FOLLOWING LINES for the Raspberry Pi Pico VS Code Extension to work ==
if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()
set(sdkVersion 2.3.1)
set(toolchainVersion 15_2_Rel1)
set(picotoolVersion 2.3.1)
set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)
if (EXISTS ${picoVscode})
    include(${picoVscode})
endif()
# ====================================================================================

# ============================================================
# MICROMOUSE - PROYECTO FINAL
# Raspberry Pi Pico 2
# Modulos: Motores, Encoders, Giroscopio y Sensores IR
# ============================================================

cmake_minimum_required(VERSION 3.13)

set(CMAKE_C_STANDARD 11)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# ---------------- CONFIGURACION VS CODE ----------------

if(WIN32)
    set(USERHOME $ENV{USERPROFILE})
else()
    set(USERHOME $ENV{HOME})
endif()

set(sdkVersion 2.3.1)
set(toolchainVersion 13_2_Rel1)
set(picotoolVersion 2.3.1)

set(picoVscode ${USERHOME}/.pico-sdk/cmake/pico-vscode.cmake)

if(EXISTS "${picoVscode}")
    include("${picoVscode}")
endif()

# ---------------- CONFIGURACION PICO 2 ----------------

set(PICO_BOARD pico2_w CACHE STRING "Board type")

include(pico_sdk_import.cmake)

# ---------------- PROYECTO ----------------

project(SE1_EQ3_EQ4_PROYECTO_FINAL C CXX ASM)

pico_sdk_init()

# ---------------- BIBLIOTECA GIROSCOPIO ----------------

add_library(giroscopio STATIC
    giroscopio.c
)

target_include_directories(giroscopio PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(giroscopio PUBLIC
    pico_stdlib
    hardware_i2c
)

# ---------------- BIBLIOTECA SENSORES IR ----------------

add_library(sensores STATIC
    sensores.c
)

target_include_directories(sensores PUBLIC
    ${CMAKE_CURRENT_LIST_DIR}
)

target_link_libraries(sensores PUBLIC
    pico_stdlib
    hardware_gpio
)

# ---------------- PROGRAMA PRINCIPAL ----------------

add_executable(SE1_EQ3_EQ4_PROYECTO_FINAL
    main.c
    encoder.c
    motor.c
)

pico_set_program_name(
    SE1_EQ3_EQ4_PROYECTO_FINAL
    "SE1_EQ3_EQ4_PROYECTO_FINAL"
)

pico_set_program_version(
    SE1_EQ3_EQ4_PROYECTO_FINAL
    "0.1"
)

# ---------------- COMUNICACION SERIAL ----------------

pico_enable_stdio_usb(
    SE1_EQ3_EQ4_PROYECTO_FINAL 1
)

pico_enable_stdio_uart(
    SE1_EQ3_EQ4_PROYECTO_FINAL 0
)

# ---------------- ARCHIVOS DE CABECERA ----------------

target_include_directories(
    SE1_EQ3_EQ4_PROYECTO_FINAL PRIVATE
    ${CMAKE_CURRENT_LIST_DIR}
)

# ---------------- BIBLIOTECAS ----------------

target_link_libraries(SE1_EQ3_EQ4_PROYECTO_FINAL
    pico_stdlib
    hardware_i2c
    hardware_gpio
    hardware_sync
    hardware_pwm
    giroscopio
    sensores
)

# ---------------- ARCHIVOS DE SALIDA ----------------

pico_add_extra_outputs(SE1_EQ3_EQ4_PROYECTO_FINAL)

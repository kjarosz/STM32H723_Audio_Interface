cmake_minimum_required(VERSION 3.22)

# Configure with a preset:   cmake --preset debug   &&   cmake --build --preset debug
# (see CMakePresets.json; the toolchain lives in cmake/arm-none-eabi.cmake)
#
# The same file builds two things, depending on the compiler:
#   - firmware for the STM32 (presets debug/release, which use the Arm toolchain file)
#   - the PC tests and the render tool (preset host, your normal compiler; see Docs/Testing.md)

project(STM32H723_audio_interface LANGUAGES C CXX)

set(CMAKE_C_STANDARD 11)
set(CMAKE_C_EXTENSIONS ON)          # gnu11, as CubeMX code expects
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)  # build/<preset>/compile_commands.json for clangd

# Strict warnings for our own code only; vendor code (HAL, CMSIS) is left at -Wall.
set(PROJECT_WARNINGS -Wall -Wextra -Wdouble-promotion -Wshadow)

# -----------------------------------------------------------------------------
# dsp: hardware-independent audio code (effects + audio engine).
# Must not include HAL or CMSIS headers: the same code is built for the PC and tested there.
# -----------------------------------------------------------------------------
add_library(dsp STATIC
  Dsp/audio_engine.cpp
  Dsp/effects/flanger.cpp
)
target_include_directories(dsp PUBLIC Dsp)
target_compile_options(dsp PRIVATE ${PROJECT_WARNINGS})

if(NOT CMAKE_CROSSCOMPILING)
  # -----------------------------------------------------------------------------
  # PC build: tests and tools only. Everything below this block is firmware.
  # -----------------------------------------------------------------------------
  enable_testing()
  add_subdirectory(Host)
  add_subdirectory(Tests)
  add_subdirectory(Tools)
  return()
endif()

enable_language(ASM)

# -----------------------------------------------------------------------------
# Vendor code generated/copied by STM32CubeMX (Core/, Drivers/, Middlewares/).
# Regenerating from the .ioc file only rewrites these, never App/ or Dsp/.
# -----------------------------------------------------------------------------
file(GLOB CUBE_SOURCES CONFIGURE_DEPENDS
  Core/Src/*.c
  Core/Startup/*.s
  Drivers/STM32H7xx_HAL_Driver/Src/*.c
)

add_library(stm32cube INTERFACE)
target_include_directories(stm32cube INTERFACE
  Core/Inc
  Drivers/STM32H7xx_HAL_Driver/Inc
  Drivers/STM32H7xx_HAL_Driver/Inc/Legacy
  Drivers/CMSIS/Device/ST/STM32H7xx/Include
  Drivers/CMSIS/Include
  Middlewares/ST/CMSIS/DSP/Include
)
target_compile_definitions(stm32cube INTERFACE
  USE_HAL_DRIVER
  STM32H723xx
  $<$<CONFIG:Debug>:DEBUG>
)
# Precompiled CMSIS-DSP (Cortex-M7, little endian, double-precision FPU). Unused today, but
# handy for things Faust is poor at (long FIRs, FFTs). --gc-sections drops it when unused.
target_link_directories(stm32cube INTERFACE Drivers/CMSIS/DSP/Lib/GCC)
target_link_libraries(stm32cube INTERFACE arm_cortexM7lfdp_math m)

# -----------------------------------------------------------------------------
# Firmware
# -----------------------------------------------------------------------------
file(GLOB APP_SOURCES CONFIGURE_DEPENDS App/*.c App/*.cpp)

set(LINKER_SCRIPT ${CMAKE_SOURCE_DIR}/STM32H723ZGTX_FLASH.ld)

add_executable(firmware ${CUBE_SOURCES} ${APP_SOURCES})
set_target_properties(firmware PROPERTIES
  OUTPUT_NAME ${PROJECT_NAME}
  SUFFIX .elf
  LINK_DEPENDS ${LINKER_SCRIPT}
)
target_include_directories(firmware PRIVATE App)
target_link_libraries(firmware PRIVATE stm32cube dsp)
set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS "${PROJECT_WARNINGS}")
target_link_options(firmware PRIVATE
  -T${LINKER_SCRIPT}
  -Wl,-Map=$<TARGET_FILE_DIR:firmware>/${PROJECT_NAME}.map
  -Wl,--print-memory-usage
)

add_custom_command(TARGET firmware POST_BUILD
  COMMAND ${CMAKE_OBJCOPY} -O ihex   $<TARGET_FILE:firmware> $<TARGET_FILE_DIR:firmware>/${PROJECT_NAME}.hex
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:firmware> $<TARGET_FILE_DIR:firmware>/${PROJECT_NAME}.bin
  COMMAND ${CMAKE_SIZE} $<TARGET_FILE:firmware>
  VERBATIM
)

# -----------------------------------------------------------------------------
# Programming and debugging over ST-LINK (SWD). Tools come from PATH, a standalone
# STM32CubeProgrammer install, or the copies bundled with STM32CubeIDE.
#
#   cmake --build --preset debug --target flash       build, then write it to the chip and reset
#   cmake --build --preset debug --target gdbserver   start the GDB server (port 61234), see Docs/Building.md
# -----------------------------------------------------------------------------
include(cmake/stm32cubeide_tools.cmake)

cubeide_tool_dir(_cubeide_programmer_dir "com.st.stm32cube.ide.mcu.externaltools.cubeprogrammer.*")
find_program(STM32_PROGRAMMER_CLI STM32_Programmer_CLI
  HINTS
    "$ENV{STM32_PROGRAMMER_DIR}"
    "C:/Program Files/STMicroelectronics/STM32Cube/STM32CubeProgrammer/bin"
    "${_cubeide_programmer_dir}"
)

cubeide_tool_dir(_cubeide_gdbserver_dir "com.st.stm32cube.ide.mcu.externaltools.stlink-gdb-server.*")
find_program(STLINK_GDBSERVER ST-LINK_gdbserver HINTS "${_cubeide_gdbserver_dir}")

if(STM32_PROGRAMMER_CLI)
  add_custom_target(flash
    COMMAND ${STM32_PROGRAMMER_CLI} -c port=SWD -w $<TARGET_FILE:firmware> -v -rst
    DEPENDS firmware
    USES_TERMINAL
  )
else()
  message(STATUS "STM32_Programmer_CLI not found: no 'flash' target")
endif()

if(STLINK_GDBSERVER AND STM32_PROGRAMMER_CLI)
  # The GDB server uses CubeProgrammer's libraries to write flash, hence -cp.
  get_filename_component(_programmer_bin "${STM32_PROGRAMMER_CLI}" DIRECTORY)
  add_custom_target(gdbserver
    COMMAND ${STLINK_GDBSERVER} --port-number 61234 --swd --verify --initialize-reset
            --stm32cubeprogrammer-path "${_programmer_bin}"
    USES_TERMINAL
  )
else()
  message(STATUS "ST-LINK_gdbserver not found: no 'gdbserver' target")
endif()

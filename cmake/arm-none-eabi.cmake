# Toolchain file for the GNU Arm Embedded toolchain (arm-none-eabi-gcc).
#
# The compiler is looked up in this order:
#   1. -DARM_TOOLCHAIN_DIR=<dir containing arm-none-eabi-gcc> on the cmake command line
#   2. the ARM_TOOLCHAIN_DIR environment variable
#   3. PATH
#   4. the copy bundled with STM32CubeIDE (C:/ST/STM32CubeIDE_*), newest version first

include(${CMAKE_CURRENT_LIST_DIR}/stm32cubeide_tools.cmake)

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

# There is no OS to run test executables on, so let CMake's compiler checks build static libraries instead.
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

if(NOT ARM_TOOLCHAIN_DIR AND DEFINED ENV{ARM_TOOLCHAIN_DIR})
  set(ARM_TOOLCHAIN_DIR "$ENV{ARM_TOOLCHAIN_DIR}")
endif()
if(NOT ARM_TOOLCHAIN_DIR)
  find_program(_gcc_on_path arm-none-eabi-gcc NO_CACHE)
  if(NOT _gcc_on_path)
    cubeide_tool_dir(ARM_TOOLCHAIN_DIR "com.st.stm32cube.ide.mcu.externaltools.gnu-tools-for-stm32.*")
  endif()
endif()
# try_compile() runs this file again in a fresh project; forward the variable to it.
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ARM_TOOLCHAIN_DIR)

if(ARM_TOOLCHAIN_DIR)
  file(TO_CMAKE_PATH "${ARM_TOOLCHAIN_DIR}" ARM_TOOLCHAIN_DIR)
  set(_prefix "${ARM_TOOLCHAIN_DIR}/arm-none-eabi-")
else()
  set(_prefix "arm-none-eabi-")
endif()

if(CMAKE_HOST_WIN32)
  set(_ext ".exe")
else()
  set(_ext "")
endif()

set(CMAKE_C_COMPILER   "${_prefix}gcc${_ext}")
set(CMAKE_CXX_COMPILER "${_prefix}g++${_ext}")
set(CMAKE_ASM_COMPILER "${_prefix}gcc${_ext}")
set(CMAKE_OBJCOPY      "${_prefix}objcopy${_ext}" CACHE FILEPATH "objcopy")
set(CMAKE_SIZE         "${_prefix}size${_ext}"    CACHE FILEPATH "size")

# Cortex-M7 with the double-precision FPU (STM32H723), hard-float ABI.
set(_cpu_flags "-mcpu=cortex-m7 -mfpu=fpv5-d16 -mfloat-abi=hard -mthumb")

set(CMAKE_C_FLAGS_INIT   "${_cpu_flags} -ffunction-sections -fdata-sections")
set(CMAKE_CXX_FLAGS_INIT "${_cpu_flags} -ffunction-sections -fdata-sections -fno-exceptions -fno-rtti -fno-use-cxa-atexit -fno-threadsafe-statics")
set(CMAKE_ASM_FLAGS_INIT "${_cpu_flags} -x assembler-with-cpp")
# newlib-nano for a small libc, nosys for stub syscalls (Core/Src/syscalls.c overrides most of them).
set(CMAKE_EXE_LINKER_FLAGS_INIT "${_cpu_flags} --specs=nano.specs --specs=nosys.specs -Wl,--gc-sections -static")

# Debug keeps light optimisation: audio code at -O0 is often too slow to keep up with the DMA.
set(CMAKE_C_FLAGS_DEBUG     "-Og -g3" CACHE STRING "")
set(CMAKE_CXX_FLAGS_DEBUG   "-Og -g3" CACHE STRING "")
set(CMAKE_C_FLAGS_RELEASE   "-O2 -g"  CACHE STRING "")
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -g"  CACHE STRING "")

# Never pick up host libraries or headers.
set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

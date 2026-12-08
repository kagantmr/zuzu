# cmake/toolchain-aarch64.cmake - AArch64 bare-metal cross toolchain.
#
# ZUZU_CROSS is the tool prefix; override it for a toolchain that is not on PATH,
# e.g. -DZUZU_CROSS=/opt/arm-gnu-toolchain/bin/aarch64-none-elf-

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR aarch64)

set(ZUZU_CROSS "aarch64-none-elf-" CACHE STRING "Cross toolchain prefix")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ZUZU_CROSS)

set(CMAKE_C_COMPILER ${ZUZU_CROSS}gcc)
set(CMAKE_ASM_COMPILER ${ZUZU_CROSS}gcc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

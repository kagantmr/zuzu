# cmake/toolchain-arm.cmake - AArch32 bare-metal cross toolchain.
#
# ZUZU_CROSS is the tool prefix; override it for a toolchain that is not on PATH,
# e.g. -DZUZU_CROSS=/opt/arm-gnu-toolchain/bin/arm-none-eabi-

set(CMAKE_SYSTEM_NAME Generic)
set(CMAKE_SYSTEM_PROCESSOR arm)

set(ZUZU_CROSS "arm-none-eabi-" CACHE STRING "Cross toolchain prefix")
list(APPEND CMAKE_TRY_COMPILE_PLATFORM_VARIABLES ZUZU_CROSS)

set(CMAKE_C_COMPILER ${ZUZU_CROSS}gcc)
set(CMAKE_ASM_COMPILER ${ZUZU_CROSS}gcc)
set(CMAKE_TRY_COMPILE_TARGET_TYPE STATIC_LIBRARY)

set(CMAKE_FIND_ROOT_PATH_MODE_PROGRAM NEVER)
set(CMAKE_FIND_ROOT_PATH_MODE_LIBRARY ONLY)
set(CMAKE_FIND_ROOT_PATH_MODE_INCLUDE ONLY)

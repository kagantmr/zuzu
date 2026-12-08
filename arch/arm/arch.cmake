# arch/arm/arch.cmake - AArch32 (ARMv7-A) build settings.
#
# Included by CMakeLists.txt once ZUZU_ARCH is known. Per-board metadata lives
# in bsp/arm/<board>/board.cmake. A new board is added to ZUZU_ARCH_BOARDS and
# given a bsp/arm/<board>/ directory (board.cmake, defconfig, layout.h, boot.h,
# linker.ld).

set(ZUZU_ARCH_BOARDS vexpress-a15 rpi4 virt)

# Code generation. A board may replace ZUZU_ARCH_CPUFLAGS with
# ZUZU_BOARD_CPUFLAGS.
set(ZUZU_ARCH_CPUFLAGS -mcpu=cortex-a15)
set(ZUZU_ARCH_KERNEL_CFLAGS)

# Userland code generation, exported to the SDK.
set(ZUZU_ARCH_USER_FP -mfloat-abi=hard -mfpu=vfpv4)
set(ZUZU_ARCH_USER_ISA -mthumb)

# Target triple of a newlib-bundling toolchain, exported to the SDK.
set(ZUZU_ARCH_NEWLIB_TRIPLE arm-none-eabi)

set(ZUZU_ARCH_QEMU_BIN qemu-system-arm)

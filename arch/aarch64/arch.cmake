# arch/aarch64/arch.cmake - AArch64 build settings.
#
# Included by CMakeLists.txt once ZUZU_ARCH is known. Per-board metadata lives
# in bsp/aarch64/<board>/board.cmake.

set(ZUZU_ARCH_BOARDS rpi4)

set(ZUZU_ARCH_CPUFLAGS -mcpu=cortex-a72)
set(ZUZU_ARCH_KERNEL_CFLAGS -mgeneral-regs-only -mstrict-align)

set(ZUZU_ARCH_USER_FP)
set(ZUZU_ARCH_USER_ISA)

set(ZUZU_ARCH_NEWLIB_TRIPLE aarch64-none-elf)

set(ZUZU_ARCH_QEMU_BIN qemu-system-aarch64)

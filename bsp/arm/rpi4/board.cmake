# bsp/arm/rpi4/board.cmake - Raspberry Pi 4, AArch32. See
# bsp/arm/vexpress-a15/board.cmake for the variables a board.cmake may set.

set(ZUZU_BOARD_CPUFLAGS -mcpu=cortex-a72 -falign-functions=64)
set(ZUZU_BOARD_SOURCES ${CMAKE_CURRENT_LIST_DIR}/boot_hooks.S)
set(ZUZU_BOARD_DTB ${CMAKE_CURRENT_LIST_DIR}/bcm2711-rpi-4-b.dtb)

set(ZUZU_QEMU_MACHINE raspi4b)
set(ZUZU_QEMU_CPU cortex-a72)
set(ZUZU_QEMU_BIN qemu-system-aarch64)
set(ZUZU_QEMU_MEM 2G)
set(ZUZU_SMOKE_NONE_REASON "QEMU models no AArch32 BCM2711; verify on real hardware")

set(ZUZU_BOOT_FILES ${CMAKE_SOURCE_DIR}/scripts/rpi4/config.txt)
# Closed-source Pi firmware (start4.elf, fixup4.dat) is not vendored; the
# rpi4-firmware target fetches it here.
set(ZUZU_BOOT_FW_DIR ${CMAKE_SOURCE_DIR}/firmware)

# bsp/aarch64/rpi4/board.cmake - Raspberry Pi 4. See
# bsp/arm/vexpress-a15/board.cmake for the variables a board.cmake may set.

set(ZUZU_BOARD_CPUFLAGS -mcpu=cortex-a72 -falign-functions=64)
set(ZUZU_BOARD_DTB ${CMAKE_CURRENT_LIST_DIR}/bcm2711-rpi-4-b.dtb)

set(ZUZU_QEMU_MACHINE raspi4b)
set(ZUZU_QEMU_CPU cortex-a72)
set(ZUZU_QEMU_MEM 2G)
# if=sd lands on the legacy SDHCI; the card slot (and emmc2drv) is EMMC2, the first generic-sdhci
set(ZUZU_QEMU_SD_DRIVE -drive file=@SD_IMG@,if=none,format=raw,id=sdcard
                       -device sd-card,drive=sdcard,bus=/generic-sdhci/sd-bus)

set(ZUZU_BOOT_FILES ${CMAKE_CURRENT_LIST_DIR}/config.txt)
# Closed-source Pi firmware (start4.elf, fixup4.dat) is not vendored; the
# rpi4-firmware target fetches it here.
set(ZUZU_BOOT_FW_DIR ${CMAKE_SOURCE_DIR}/firmware)

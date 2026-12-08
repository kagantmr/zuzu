# bsp/arm/vexpress-a15/board.cmake - Versatile Express Cortex-A15 (QEMU only).
#
# Variables a board.cmake may set (paths absolute; CMAKE_CURRENT_LIST_DIR is the board):
#   ZUZU_BOARD_CPUFLAGS      replaces ZUZU_ARCH_CPUFLAGS
#   ZUZU_BOARD_SOURCES       board sources linked into the kernel
#   ZUZU_BOARD_DTB           device tree passed to QEMU and the boot partition
#   ZUZU_QEMU_MACHINE/CPU    QEMU -M and -cpu
#   ZUZU_QEMU_BIN            QEMU binary; default ZUZU_ARCH_QEMU_BIN
#   ZUZU_QEMU_MEM            QEMU -m; default 64M
#   ZUZU_QEMU_NET            QEMU NIC flags
#   ZUZU_QEMU_NIC_MODEL      bare NIC model name, for userland bridged/pcap runs
#   ZUZU_QEMU_SD_DRIVE       QEMU flags attaching an SD image; @SD_IMG@ is the image
#   ZUZU_SMOKE_NONE_REASON   set when QEMU cannot boot the board; smoke is build-only
#   ZUZU_BOOT_FILES          extra files for the boot partition (bootfs target)
#   ZUZU_BOOT_FW_DIR         vendor firmware copied into the boot partition

set(ZUZU_BOARD_CPUFLAGS -mcpu=cortex-a15 -falign-functions=64)
set(ZUZU_BOARD_SOURCES ${CMAKE_CURRENT_LIST_DIR}/boot_hooks.S)
set(ZUZU_BOARD_DTB ${CMAKE_CURRENT_LIST_DIR}/vexpress-v2p-ca15-tc1.dtb)

set(ZUZU_QEMU_MACHINE vexpress-a15)
set(ZUZU_QEMU_CPU cortex-a15)
set(ZUZU_QEMU_MEM 64M)
set(ZUZU_QEMU_NET -nic user,model=lan9118)
set(ZUZU_QEMU_NIC_MODEL lan9118)
set(ZUZU_QEMU_SD_DRIVE -drive file=@SD_IMG@,if=sd,format=raw)

# bsp/arm/virt/board.cmake - QEMU virt machine, AArch32. See
# bsp/arm/vexpress-a15/board.cmake for the variables a board.cmake may set.

set(ZUZU_BOARD_SOURCES ${CMAKE_CURRENT_LIST_DIR}/boot_hooks.S)
set(ZUZU_BOARD_DTB ${CMAKE_CURRENT_LIST_DIR}/virt.dtb)

set(ZUZU_QEMU_MACHINE virt,gic-version=2,virtualization=on)
set(ZUZU_QEMU_CPU cortex-a15)
set(ZUZU_QEMU_MEM 1G)

# cmake/run.cmake - boot the kernel and tests/init under QEMU.
#
#   run     boot on the serial console (Ctrl-A X quits)
#   debug   boot stopped, gdb on tcp::1234 (symbols: zuzu.elf)
#   smoke   boot headless and wait for tests/init's marker
#
# QEMU's -initrd patches the DTB's /chosen with the initrd location, which the
# kernel reads at boot. Boards QEMU cannot emulate set ZUZU_SMOKE_NONE_REASON;
# their smoke target only checks that the image builds.

set(ZUZU_SMOKE_TIMEOUT 60 CACHE STRING "Seconds smoke waits for tests/init")
set(ZUZU_SMOKE_MARKER "zuzu init: up")

set(ZUZU_QEMU_ARGS
  -M ${ZUZU_QEMU_MACHINE} -cpu ${ZUZU_QEMU_CPU} -m ${ZUZU_QEMU_MEM}
  -dtb ${ZUZU_BOARD_DTB} -initrd ${ZUZU_INITRD} -nographic
  -kernel ${ZUZU_IMG})

if(ZUZU_SMOKE_NONE_REASON)
  foreach(_t run debug)
    add_custom_target(${_t}
      COMMAND ${CMAKE_COMMAND} -E echo "${_t}: ${ZUZU_BOARD} cannot boot under QEMU: ${ZUZU_SMOKE_NONE_REASON}"
      COMMAND ${CMAKE_COMMAND} -E false
      VERBATIM)
  endforeach()
  add_custom_target(smoke
    COMMAND ${CMAKE_COMMAND} -E echo "smoke: ${ZUZU_BOARD} build-only: ${ZUZU_SMOKE_NONE_REASON}"
    DEPENDS img initrd $<$<BOOL:${ZUZU_BOOT_FILES}>:bootfs>
    VERBATIM)
  return()
endif()

add_custom_target(run
  COMMAND ${ZUZU_QEMU_BIN} ${ZUZU_QEMU_ARGS} ${ZUZU_QEMU_NET}
  DEPENDS img initrd
  USES_TERMINAL
  COMMENT "Booting ${ZUZU_BOARD} under QEMU (Ctrl-A X quits)"
  VERBATIM)

add_custom_target(debug
  COMMAND ${CMAKE_COMMAND} -E echo "debug: QEMU stopped, attach gdb to tcp::1234 with $<TARGET_FILE:zuzu.elf>"
  COMMAND ${ZUZU_QEMU_BIN} ${ZUZU_QEMU_ARGS} ${ZUZU_QEMU_NET} -S -gdb tcp::1234
  DEPENDS img initrd zuzu.elf
  USES_TERMINAL
  COMMENT "Booting ${ZUZU_BOARD} stopped, gdb on tcp::1234"
  VERBATIM)

add_custom_target(smoke
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/smoke.py
          --expect ${ZUZU_SMOKE_MARKER} --timeout ${ZUZU_SMOKE_TIMEOUT} --
          ${ZUZU_QEMU_BIN} ${ZUZU_QEMU_ARGS} -no-reboot
  DEPENDS img initrd
  USES_TERMINAL
  COMMENT "Smoke-testing ${ZUZU_BOARD}"
  VERBATIM)

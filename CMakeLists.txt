# zuzu - kernel build.
#
#   cmake --preset arm-vexpress-a15            configure (cmake --list-presets)
#   cmake --build --preset arm-vexpress-a15    kernel, zuzu.img, tests/init initrd
#   cmake --build --preset arm-vexpress-a15 --target smoke
#   cmake --install build/arm-vexpress-a15 --prefix <sdk>
#
# One build directory per board, build/<arch>-<board>/, each with its own
# .config. The kernel source list below is gated by the selected Kconfig
# symbols and board, so a driver or subsystem is selected rather than merely
# present.

cmake_minimum_required(VERSION 3.31)

if(NOT CMAKE_TOOLCHAIN_FILE)
  message(FATAL_ERROR "zuzu cross-compiles: configure with a preset, "
    "e.g. cmake --preset arm-vexpress-a15 (cmake --list-presets)")
endif()

file(STRINGS core/version.h _zuzu_version_lines REGEX "#define ZUZU_VERSION_(MAJOR|MINOR|PATCH) ")
foreach(_l IN LISTS _zuzu_version_lines)
  string(REGEX MATCH "ZUZU_VERSION_([A-Z]+) ([0-9]+)" _ "${_l}")
  set(_zuzu_version_${CMAKE_MATCH_1} ${CMAKE_MATCH_2})
endforeach()

project(zuzu
  VERSION ${_zuzu_version_MAJOR}.${_zuzu_version_MINOR}.${_zuzu_version_PATCH}
  LANGUAGES C ASM)

find_package(Python3 REQUIRED COMPONENTS Interpreter)

# ---- arch and board ------------------------------------------------------------
set(ZUZU_ARCH "" CACHE STRING "Architecture: arm or aarch64")
set(ZUZU_BOARD "" CACHE STRING "Board, one of the arch's ZUZU_ARCH_BOARDS")

if(NOT EXISTS ${CMAKE_SOURCE_DIR}/arch/${ZUZU_ARCH}/arch.cmake)
  message(FATAL_ERROR "unknown ZUZU_ARCH '${ZUZU_ARCH}'; configure with a preset")
endif()
include(arch/${ZUZU_ARCH}/arch.cmake)
if(NOT ZUZU_BOARD IN_LIST ZUZU_ARCH_BOARDS)
  message(FATAL_ERROR "unknown ZUZU_BOARD '${ZUZU_BOARD}' for ${ZUZU_ARCH}; "
    "valid boards: ${ZUZU_ARCH_BOARDS}")
endif()

set(ZUZU_ARCH_DIR  ${CMAKE_SOURCE_DIR}/arch/${ZUZU_ARCH})
set(ZUZU_BOARD_DIR ${CMAKE_SOURCE_DIR}/bsp/${ZUZU_ARCH}/${ZUZU_BOARD})
include(${ZUZU_BOARD_DIR}/board.cmake)

if(ZUZU_BOARD_CPUFLAGS)
  set(ZUZU_CPUFLAGS ${ZUZU_BOARD_CPUFLAGS})
else()
  set(ZUZU_CPUFLAGS ${ZUZU_ARCH_CPUFLAGS})
endif()
if(NOT ZUZU_QEMU_BIN)
  set(ZUZU_QEMU_BIN ${ZUZU_ARCH_QEMU_BIN})
endif()
if(NOT ZUZU_QEMU_MEM)
  set(ZUZU_QEMU_MEM 64M)
endif()

include(cmake/kconfig.cmake)

# ---- kernel flags --------------------------------------------------------------
# One-shot report mode for the analyze target: -fanalyzer instead of -Werror.
option(ZUZU_ANALYZE "Build the kernel under -fanalyzer (analyze target)" OFF)

set(ZUZU_KERNEL_WARNINGS
  -Wall -Wextra -Werror -Wshadow -Wconversion -Wsign-conversion -Wcast-align -Wcast-qual
  -Wstrict-prototypes -Wmissing-prototypes -Wformat=2 -Wundef -Wvla -Walloca
  -Wnull-dereference -Wduplicated-cond -Wduplicated-branches -Wlogical-op)
if(ZUZU_ANALYZE)
  list(REMOVE_ITEM ZUZU_KERNEL_WARNINGS -Werror)
  list(APPEND ZUZU_KERNEL_WARNINGS -fanalyzer)
endif()

set(ZUZU_KERNEL_CFLAGS
  -ffreestanding -O${CONFIG_CC_OPT_LEVEL} -fno-omit-frame-pointer
  ${ZUZU_KERNEL_WARNINGS} -fno-common
  ${ZUZU_CPUFLAGS} ${ZUZU_ARCH_KERNEL_CFLAGS})
if(CONFIG_DEBUG_BUILD)
  list(APPEND ZUZU_KERNEL_CFLAGS -g)
endif()
if(CONFIG_UBSAN)
  list(APPEND ZUZU_KERNEL_CFLAGS -fsanitize=undefined)
endif()
set(ZUZU_LTO_FLAGS $<$<BOOL:${CONFIG_LTO}>:-flto=auto>)

# The kernel sees abi/, common/, klib/ and its own trees, never a user libc.
set(ZUZU_ABI_INCLUDE_DIRS
  ${CMAKE_SOURCE_DIR}/abi/include ${CMAKE_SOURCE_DIR}/abi/arch/${ZUZU_ARCH}/include)
set(ZUZU_COMMON_INCLUDE_DIRS
  ${CMAKE_SOURCE_DIR}/common/include ${CMAKE_SOURCE_DIR}/common/arch/${ZUZU_ARCH}/include)
set(ZUZU_KERNEL_INCLUDE_DIRS
  ${CMAKE_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/klib/include
  ${ZUZU_ABI_INCLUDE_DIRS} ${ZUZU_COMMON_INCLUDE_DIRS}
  ${CMAKE_SOURCE_DIR}/arch/include ${ZUZU_ARCH_DIR}/include
  ${CMAKE_BINARY_DIR}/include ${CMAKE_SOURCE_DIR}/vendor/libfdt)

# Paths the kernel prints or includes stay relative to the source tree.
file(RELATIVE_PATH ZUZU_BOARD_REL ${CMAKE_SOURCE_DIR} ${ZUZU_BOARD_DIR})
file(RELATIVE_PATH ZUZU_ELF_REL ${CMAKE_SOURCE_DIR} ${CMAKE_BINARY_DIR}/zuzu.elf)
set(ZUZU_KERNEL_DEFINES
  __ZUZU__
  BOARD_LAYOUT_H="${ZUZU_BOARD_REL}/layout.h"
  BOARD_BOOT_H="${ZUZU_BOARD_REL}/boot.h"
  ZUZU_ELF_PATH="${ZUZU_ELF_REL}")
if(CONFIG_DEBUG_BUILD)
  list(APPEND ZUZU_KERNEL_DEFINES DEBUG ZUZU_BANNER_SHOW_ADDR)
else()
  list(APPEND ZUZU_KERNEL_DEFINES NDEBUG)
endif()

add_library(zuzu_kernel_flags INTERFACE)
target_compile_options(zuzu_kernel_flags INTERFACE
  ${ZUZU_KERNEL_CFLAGS}
  -fmacro-prefix-map=${CMAKE_SOURCE_DIR}/=
  "SHELL:-include ${ZUZU_KCONFIG_AUTOCONF}")
target_include_directories(zuzu_kernel_flags INTERFACE ${ZUZU_KERNEL_INCLUDE_DIRS})
target_compile_definitions(zuzu_kernel_flags INTERFACE ${ZUZU_KERNEL_DEFINES})

# ---- kernel sources ------------------------------------------------------------
set(ZUZU_KERNEL_SOURCES
  core/kprintf.c
  core/strfmt_float.c
  core/ksym.c
  core/panic.c

  drivers/driver.c
  drivers/uart/uart.c
  $<$<BOOL:${CONFIG_UART_PL011}>:drivers/uart/pl011.c>

  kernel/boot_info.c
  $<$<BOOL:${CONFIG_ZUZU_BENCH}>:kernel/bench.c>
  kernel/kmain.c
  kernel/syspage.c
  kernel/dev/fdt_wrappers.c
  kernel/mm/alloc.c
  kernel/mm/mem_object.c
  kernel/mm/pmm/pmm.c
  kernel/mm/pmm/pmm_pressure.c
  kernel/mm/pmm/pmm_zero.c
  kernel/mm/vmm/ioremap.c
  kernel/mm/vmm/vmm_boot.c
  kernel/mm/vmm/vmm_map.c
  kernel/mm/vmm/vmm_region.c
  kernel/mm/vmm/vmm_user.c
  kernel/ipc/event.c
  kernel/ipc/port.c
  kernel/ipc/msg.c
  kernel/ipc/observer.c
  kernel/irq/irq_relay.c
  kernel/loader/boot_programs.c
  kernel/loader/initrd.c
  kernel/sched/sched.c
  kernel/space/handle.c
  kernel/space/space.c
  kernel/svc/svc.c
  kernel/svc/svc_bind.c
  kernel/svc/svc_call.c
  kernel/svc/svc_create.c
  kernel/svc/svc_managehandle.c
  kernel/svc/svc_managememory.c
  kernel/svc/svc_managetask.c
  kernel/svc/svc_quit.c
  kernel/svc/svc_reply.c
  kernel/svc/svc_signal.c
  kernel/svc/svc_sleep.c
  kernel/svc/svc_waiton.c
  kernel/svc/svc_yield.c
  kernel/svc/dispatch.c
  kernel/svc/svc_log.c
  kernel/svc/svc_hold.c
  kernel/task/kernel_load.c
  kernel/task/kstack.c
  kernel/task/task.c
  kernel/lbx/lbx.c)

if(ZUZU_ARCH STREQUAL "arm")
  list(APPEND ZUZU_KERNEL_SOURCES
    arch/arm/cache.c
    arch/arm/platform.c
    arch/arm/context.c
    arch/arm/early.c
    arch/arm/vfp.S
    arch/arm/boot/_start.S
    arch/arm/exceptions/entry.S
    arch/arm/exceptions/exception.c
    arch/arm/exceptions/switch.S
    arch/arm/exceptions/vectors.S
    arch/arm/exceptions/svc.c
    arch/arm/irq/gicv2.c
    arch/arm/irq/irq.c
    arch/arm/mmu/asid.c
    arch/arm/mmu/l2_pool.c
    arch/arm/mmu/mmu.c
    arch/arm/timer/generic_timer.c)
elseif(ZUZU_ARCH STREQUAL "aarch64")
  list(APPEND ZUZU_KERNEL_SOURCES
    arch/aarch64/cache.c
    arch/aarch64/platform.c
    arch/aarch64/context.c
    arch/aarch64/early.c
    arch/aarch64/vfp.S
    arch/aarch64/boot/_start.S
    arch/aarch64/exceptions/exception.c
    arch/aarch64/exceptions/user_exception.c
    arch/aarch64/exceptions/aarch32.c
    arch/aarch64/exceptions/switch.S
    arch/aarch64/exceptions/entry.S
    arch/aarch64/exceptions/serror.c
    arch/aarch64/mmu/asid.c
    arch/aarch64/mmu/mmu.c
    arch/aarch64/irq/gicv2.c
    arch/aarch64/irq/irq.c
    arch/aarch64/timer/generic_timer.c)
endif()

list(APPEND ZUZU_KERNEL_SOURCES
  ${ZUZU_BOARD_SOURCES}
  vendor/libfdt/fdt.c
  vendor/libfdt/fdt_ro.c
  vendor/libfdt/fdt_strerror.c)

# Shared with userland's libc: one source, compiled here with kernel flags.
set(ZUZU_COMMON_SOURCES
  common/src/bsearch.c
  common/src/cpio.c
  common/src/mem.c
  common/src/snprintf.c
  common/src/string.c
  common/src/zxf.c)
if(ZUZU_ARCH STREQUAL "arm")
  list(APPEND ZUZU_COMMON_SOURCES
    common/arch/arm/src/memcpy.S
    common/arch/arm/src/memset.S
    common/arch/arm/src/aeabi.S)
elseif(ZUZU_ARCH STREQUAL "aarch64")
  list(APPEND ZUZU_COMMON_SOURCES
    common/arch/aarch64/src/memcpy.S
    common/arch/aarch64/src/memset.S)
endif()

# Vendored libfdt keeps upstream's type and const handling; the two kernel
# files that include libfdt.h trip the same warnings through its inline helpers.
set_source_files_properties(
  vendor/libfdt/fdt.c vendor/libfdt/fdt_ro.c vendor/libfdt/fdt_strerror.c
  kernel/boot_info.c kernel/dev/fdt_wrappers.c
  PROPERTIES COMPILE_OPTIONS "-Wno-conversion;-Wno-sign-conversion;-Wno-cast-qual;-Wno-cast-align")

# ---- asm offsets ---------------------------------------------------------------
# Struct offsets for assembly: asm-offsets.c is compiled to assembly only (-S)
# and its "->SYM value" markers become #defines. No LTO, which would make -S
# emit bytecode.
set(ZUZU_ASM_OFFSETS_H ${CMAKE_BINARY_DIR}/include/generated/asm-offsets.h)

add_library(zuzu_asm_offsets OBJECT ${ZUZU_ARCH_DIR}/asm-offsets.c)
target_link_libraries(zuzu_asm_offsets PRIVATE zuzu_kernel_flags)
target_compile_options(zuzu_asm_offsets PRIVATE -S)

add_custom_command(
  OUTPUT ${ZUZU_ASM_OFFSETS_H}
  COMMAND ${CMAKE_COMMAND} -DIN=$<TARGET_OBJECTS:zuzu_asm_offsets> -DOUT=${ZUZU_ASM_OFFSETS_H}
          -P ${CMAKE_SOURCE_DIR}/cmake/asm_offsets.cmake
  DEPENDS $<TARGET_OBJECTS:zuzu_asm_offsets> ${CMAKE_SOURCE_DIR}/cmake/asm_offsets.cmake
  COMMENT "Generating asm-offsets.h"
  VERBATIM)
add_custom_target(zuzu_asm_offsets_h DEPENDS ${ZUZU_ASM_OFFSETS_H})

# ---- libk and the kernel image ---------------------------------------------------
add_library(k STATIC ${ZUZU_COMMON_SOURCES})
target_link_libraries(k PRIVATE zuzu_kernel_flags)
target_compile_options(k PRIVATE ${ZUZU_LTO_FLAGS})

add_library(zuzu_kobj OBJECT ${ZUZU_KERNEL_SOURCES})
target_link_libraries(zuzu_kobj PRIVATE zuzu_kernel_flags)
target_compile_options(zuzu_kobj PRIVATE ${ZUZU_LTO_FLAGS})
add_dependencies(zuzu_kobj zuzu_asm_offsets_h)

execute_process(
  COMMAND ${CMAKE_C_COMPILER} ${ZUZU_CPUFLAGS} -print-libgcc-file-name
  OUTPUT_VARIABLE ZUZU_LIBGCC OUTPUT_STRIP_TRAILING_WHITESPACE
  COMMAND_ERROR_IS_FATAL ANY)

set(ZUZU_LINKER_SCRIPT ${ZUZU_BOARD_DIR}/linker.ld)

function(zuzu_kernel_link target map)
  # -L lets the linker scripts' INCLUDE lines resolve from the source root.
  target_link_options(${target} PRIVATE
    -nostdlib -L${CMAKE_SOURCE_DIR} -T ${ZUZU_LINKER_SCRIPT} LINKER:-Map=${map} ${ZUZU_LTO_FLAGS})
  target_link_libraries(${target} PRIVATE k ${ZUZU_LIBGCC})
  set_target_properties(${target} PROPERTIES LINK_DEPENDS ${ZUZU_LINKER_SCRIPT})
endfunction()

# Two-pass link: pass 1 exists only to give symbol.py a symbol table, which pass
# 2 links in as ksymtab.c. Safe because ksymtab.c is pure data (no .text), so
# the addresses pass 1 captured still hold in pass 2.
add_executable(zuzu-pass1 $<TARGET_OBJECTS:zuzu_kobj>)
set_target_properties(zuzu-pass1 PROPERTIES SUFFIX .elf)
zuzu_kernel_link(zuzu-pass1 ${CMAKE_BINARY_DIR}/zuzu-pass1.map)

set(ZUZU_KSYMTAB_C ${CMAKE_BINARY_DIR}/ksymtab.c)
add_custom_command(
  OUTPUT ${ZUZU_KSYMTAB_C}
  COMMAND ${CMAKE_COMMAND} -E rm -f ${ZUZU_KSYMTAB_C}
  COMMAND ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/symbol.py
          --nm ${CMAKE_NM} $<TARGET_FILE:zuzu-pass1> ${ZUZU_KSYMTAB_C}
  DEPENDS zuzu-pass1 ${CMAKE_SOURCE_DIR}/scripts/symbol.py
  COMMENT "Generating ksymtab.c"
  VERBATIM)

# ksymtab first, as an object library: CMake would otherwise place a target's
# own sources after the objects it pulls in.
add_library(zuzu_ksymtab OBJECT ${ZUZU_KSYMTAB_C})
target_link_libraries(zuzu_ksymtab PRIVATE zuzu_kernel_flags)
target_compile_options(zuzu_ksymtab PRIVATE ${ZUZU_LTO_FLAGS})

add_executable(zuzu.elf $<TARGET_OBJECTS:zuzu_ksymtab> $<TARGET_OBJECTS:zuzu_kobj>)
set_target_properties(zuzu.elf PROPERTIES OUTPUT_NAME zuzu SUFFIX .elf)
zuzu_kernel_link(zuzu.elf ${CMAKE_BINARY_DIR}/zuzu.map)
if(NOT CONFIG_DEBUG_BUILD)
  add_custom_command(TARGET zuzu.elf POST_BUILD
    COMMAND ${CMAKE_OBJCOPY} --strip-debug $<TARGET_FILE:zuzu.elf>
    VERBATIM)
endif()

# Raw image for QEMU and real hardware (kernel= in the Pi 4 config.txt).
set(ZUZU_IMG ${CMAKE_BINARY_DIR}/zuzu.img)
add_custom_command(
  OUTPUT ${ZUZU_IMG}
  COMMAND ${CMAKE_OBJCOPY} -O binary $<TARGET_FILE:zuzu.elf> ${ZUZU_IMG}
  DEPENDS zuzu.elf
  VERBATIM)
add_custom_target(img ALL DEPENDS ${ZUZU_IMG})

include(cmake/init.cmake)
include(cmake/run.cmake)
include(cmake/checks.cmake)
include(cmake/sdk.cmake)

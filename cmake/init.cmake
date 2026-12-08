# cmake/init.cmake - tests/init, its initrd, and the board boot partition.
#
# tests/init is the minimal root service the kernel smoke test boots. It is
# built against the ABI headers only, so the kernel can be checked without
# zuzuOS.

set(ZUZU_INIT_DIR ${CMAKE_SOURCE_DIR}/tests/init)
set(ZUZU_INIT_OUT ${CMAKE_BINARY_DIR}/tests/init)
set(ZUZU_INIT_LD  ${ZUZU_INIT_DIR}/init.ld)
set(ZUZU_INIT_ZXF ${ZUZU_INIT_OUT}/init.zxf)
set(ZUZU_INITRD   ${CMAKE_BINARY_DIR}/initrd.cpio)

add_executable(init ${ZUZU_INIT_DIR}/init.c)
set_target_properties(init PROPERTIES
  SUFFIX .elf
  RUNTIME_OUTPUT_DIRECTORY ${ZUZU_INIT_OUT}
  LINK_DEPENDS ${ZUZU_INIT_LD})
target_compile_options(init PRIVATE
  -ffreestanding -nostdlib -O2 -Wall -Wextra -Werror -Wshadow
  ${ZUZU_CPUFLAGS} ${ZUZU_ARCH_USER_FP} -g)
target_include_directories(init PRIVATE ${ZUZU_ABI_INCLUDE_DIRS})
target_link_options(init PRIVATE -nostdlib -T ${ZUZU_INIT_LD})

add_custom_command(
  OUTPUT ${ZUZU_INIT_ZXF}
  COMMAND ${CMAKE_OBJCOPY} --strip-debug $<TARGET_FILE:init> ${ZUZU_INIT_ZXF}.stripped
  COMMAND sh -c "'${Python3_EXECUTABLE}' '${CMAKE_SOURCE_DIR}/scripts/elf2zxf.py' \
'${ZUZU_INIT_ZXF}.stripped' -o '${ZUZU_INIT_ZXF}' > /dev/null"
  DEPENDS init ${CMAKE_SOURCE_DIR}/scripts/elf2zxf.py
  VERBATIM)

# bin/init plus the boot.manifest that names it the root service.
find_program(ZUZU_CPIO cpio REQUIRED)
add_custom_command(
  OUTPUT ${ZUZU_INITRD}
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_BINARY_DIR}/initrd
  COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/initrd/bin
  COMMAND ${CMAKE_COMMAND} -E copy ${ZUZU_INIT_ZXF} ${CMAKE_BINARY_DIR}/initrd/bin/init
  COMMAND ${CMAKE_COMMAND} -E copy ${ZUZU_INIT_DIR}/boot.manifest ${CMAKE_BINARY_DIR}/initrd/boot.manifest
  COMMAND sh -c "cd '${CMAKE_BINARY_DIR}/initrd' && \
find . -not -name '.' | sort | '${ZUZU_CPIO}' -o -H newc > '${ZUZU_INITRD}' 2>/dev/null"
  DEPENDS ${ZUZU_INIT_ZXF} ${ZUZU_INIT_DIR}/boot.manifest
  VERBATIM)
add_custom_target(initrd ALL DEPENDS ${ZUZU_INITRD})

# ---- boot partition ----------------------------------------------------------------
# Boards that boot from their own SD card list extra files in ZUZU_BOOT_FILES.
# bootfs stages them with zuzu.img, the initrd and the dtb; copy its contents
# onto the card's FAT32 boot partition.
if(ZUZU_BOOT_FILES)
  set(ZUZU_BOOTFS ${CMAKE_BINARY_DIR}/bootfs)
  add_custom_target(bootfs
    COMMAND ${CMAKE_COMMAND} -E rm -rf ${ZUZU_BOOTFS}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${ZUZU_BOOTFS}
    COMMAND ${CMAKE_COMMAND} -E copy ${ZUZU_BOOT_FILES} ${ZUZU_IMG} ${ZUZU_INITRD}
            ${ZUZU_BOARD_DTB} ${ZUZU_BOOTFS}
    COMMAND sh -c "if [ -d '${ZUZU_BOOT_FW_DIR}' ]; then cp -R '${ZUZU_BOOT_FW_DIR}/.' '${ZUZU_BOOTFS}/'; \
else echo 'bootfs: no ${ZUZU_BOOT_FW_DIR}; the card must already carry the vendor firmware (build the rpi4-firmware target)'; fi"
    COMMAND ${CMAKE_COMMAND} -E echo "bootfs: ${ZUZU_BOOTFS} ready; copy its contents onto the FAT32 boot partition"
    DEPENDS img initrd
    COMMENT "Staging the boot partition in bootfs/"
  VERBATIM)
endif()

# Pi 4 firmware fetch, never part of a build: it downloads from
# github.com/raspberrypi/firmware, which is closed-source and separately
# licensed, so it is not vendored.
if(ZUZU_BOARD STREQUAL "rpi4")
  set(ZUZU_RPI_FW_BASE https://raw.githubusercontent.com/raspberrypi/firmware/master/boot)
  add_custom_target(rpi4-firmware
    COMMAND ${CMAKE_COMMAND} -E make_directory ${ZUZU_BOOT_FW_DIR}
    COMMAND curl -fsSL -o ${ZUZU_BOOT_FW_DIR}/start4.elf ${ZUZU_RPI_FW_BASE}/start4.elf
    COMMAND curl -fsSL -o ${ZUZU_BOOT_FW_DIR}/fixup4.dat ${ZUZU_RPI_FW_BASE}/fixup4.dat
    COMMENT "Fetching the Pi 4 firmware into firmware/"
  VERBATIM)
endif()

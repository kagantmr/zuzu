# cmake/sdk.cmake - install the kernel SDK for one board.
#
#   cmake --install build/<arch>-<board> --prefix <sdk>
#
#   boot/                         zuzu.elf, zuzu.img, the dtb, the board's boot files
#   include/                      abi/ and common/ headers (zuzu/, zuzu/arch/, cpu/, ...)
#   share/zuzu/common/src/        the shared sources, for userland's libc
#   share/zuzu/scripts/           host tools userland images need (elf2zxf, smoke)
#   lib/cmake/ZuzuKernel/         ZuzuKernelConfig.cmake, version file, toolchain files

include(CMakePackageConfigHelpers)

set(_cmake_dir lib/cmake/ZuzuKernel)

install(FILES $<TARGET_FILE:zuzu.elf> ${ZUZU_IMG} ${ZUZU_BOARD_DTB} ${ZUZU_BOOT_FILES}
  DESTINATION boot)

foreach(_d IN LISTS ZUZU_ABI_INCLUDE_DIRS ZUZU_COMMON_INCLUDE_DIRS)
  install(DIRECTORY ${_d}/ DESTINATION include)
endforeach()

# Userland's libc builds every shared source; the kernel links only those it uses.
file(GLOB ZUZU_SDK_COMMON_SOURCES CONFIGURE_DEPENDS
  ${CMAKE_SOURCE_DIR}/common/src/*.c ${CMAKE_SOURCE_DIR}/common/arch/${ZUZU_ARCH}/src/*.S)
install(FILES ${ZUZU_SDK_COMMON_SOURCES} DESTINATION share/zuzu/common/src)
install(PROGRAMS scripts/elf2zxf.py scripts/smoke.py DESTINATION share/zuzu/scripts)

install(FILES cmake/toolchain-${ZUZU_ARCH}.cmake DESTINATION ${_cmake_dir})

# Only the config values userland reads; the kernel's autoconf.h is never installed.
set(ZUZU_SDK_CONFIG_SYMS CONFIG_DEBUG_BUILD CONFIG_USER_CC_OPT_LEVEL CONFIG_ZUZU_BENCH CONFIG_LOG_LEVEL)
set(ZUZU_SDK_CONFIG "")
foreach(_s IN LISTS ZUZU_SDK_CONFIG_SYMS)
  string(APPEND ZUZU_SDK_CONFIG "set(ZUZU_${_s} \"${${_s}}\")\n")
endforeach()

foreach(_f IN LISTS ZUZU_SDK_COMMON_SOURCES)
  get_filename_component(_n ${_f} NAME)
  list(APPEND ZUZU_SDK_COMMON_SOURCE_NAMES ${_n})
endforeach()
get_filename_component(ZUZU_SDK_DTB_NAME ${ZUZU_BOARD_DTB} NAME)
set(ZUZU_SDK_BOOT_FILE_NAMES)
foreach(_f IN LISTS ZUZU_BOOT_FILES)
  get_filename_component(_n ${_f} NAME)
  list(APPEND ZUZU_SDK_BOOT_FILE_NAMES ${_n})
endforeach()

configure_file(cmake/ZuzuKernelConfig.cmake.in ${CMAKE_BINARY_DIR}/ZuzuKernelConfig.cmake @ONLY)
write_basic_package_version_file(${CMAKE_BINARY_DIR}/ZuzuKernelConfigVersion.cmake
  VERSION ${PROJECT_VERSION} COMPATIBILITY SameMinorVersion ARCH_INDEPENDENT)
install(FILES ${CMAKE_BINARY_DIR}/ZuzuKernelConfig.cmake ${CMAKE_BINARY_DIR}/ZuzuKernelConfigVersion.cmake
  DESTINATION ${_cmake_dir})

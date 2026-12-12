# cmake/kconfig.cmake - Kconfig at configure time.
#
# Each build directory keeps its own .config, seeded from the board defconfig.
# Configuring runs scripts/kconf.py, which writes include/config/autoconf.h for
# the compiler and include/config/config.cmake for this build; both are only
# rewritten when their contents change. CMake re-runs the configure step when
# .config or any Kconfig file changes, so menuconfig and scripts/config edits
# reach the next build.
#
# Expects ZUZU_BOARD_DIR and Python3_EXECUTABLE. Sets every CONFIG_* symbol as a
# normal variable, and ZUZU_KCONFIG_AUTOCONF.

set(ZUZU_KCONFIG_CONFIG    ${CMAKE_BINARY_DIR}/.config)
set(ZUZU_KCONFIG_DEFCONFIG ${ZUZU_BOARD_DIR}/defconfig)
set(ZUZU_KCONFIG_OUT       ${CMAKE_BINARY_DIR}/include/config)
set(ZUZU_KCONFIG_AUTOCONF  ${ZUZU_KCONFIG_OUT}/autoconf.h)

# CONFIG_* given with -D would split the build: CMake would see one value while
# autoconf.h carries another. The config file is the only place they live.
get_cmake_property(_zuzu_cache_vars CACHE_VARIABLES)
foreach(_v IN LISTS _zuzu_cache_vars)
  if(_v MATCHES "^CONFIG_")
    unset(${_v} CACHE)
    message(FATAL_ERROR "${_v} cannot be set on the cmake command line. Edit the config "
      "instead: cmake --build <build-dir> --target menuconfig, or "
      "scripts/config --set ${_v}=<value>")
  endif()
endforeach()

set(_zuzu_kconf ${Python3_EXECUTABLE} ${CMAKE_SOURCE_DIR}/scripts/kconf.py
    --kconfig Kconfig --config ${ZUZU_KCONFIG_CONFIG})

if(NOT EXISTS ${ZUZU_KCONFIG_CONFIG})
  execute_process(
    COMMAND ${_zuzu_kconf} olddefconfig --defconfig ${ZUZU_KCONFIG_DEFCONFIG}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    COMMAND_ERROR_IS_FATAL ANY)
endif()

execute_process(
  COMMAND ${_zuzu_kconf} sync --out ${ZUZU_KCONFIG_OUT}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  COMMAND_ERROR_IS_FATAL ANY)

include(${ZUZU_KCONFIG_OUT}/config.cmake)
if(NOT CONFIG_ZUZU_VALID)
  message(FATAL_ERROR "${ZUZU_KCONFIG_OUT}/config.cmake carries no configuration; "
    "regenerate it: cmake --build ${CMAKE_BINARY_DIR} --target defconfig")
endif()

set(_zuzu_kconfig_files ${CMAKE_SOURCE_DIR}/Kconfig)
foreach(_d core kernel drivers arch bsp)
  file(GLOB_RECURSE _f ${CMAKE_SOURCE_DIR}/${_d}/Kconfig)
  list(APPEND _zuzu_kconfig_files ${_f})
endforeach()
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS
  ${ZUZU_KCONFIG_CONFIG} ${_zuzu_kconfig_files}
  ${CMAKE_SOURCE_DIR}/scripts/kconf.py)

# The editing targets change .config; the next build re-runs configure.
foreach(_cmd menuconfig olddefconfig defconfig)
  add_custom_target(${_cmd}
    COMMAND ${_zuzu_kconf} ${_cmd} --defconfig ${ZUZU_KCONFIG_DEFCONFIG} --out ${ZUZU_KCONFIG_OUT}
    WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
    USES_TERMINAL
    VERBATIM)
endforeach()

add_custom_target(savedefconfig
  COMMAND ${_zuzu_kconf} savedefconfig --defconfig ${ZUZU_KCONFIG_DEFCONFIG}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL
  VERBATIM)

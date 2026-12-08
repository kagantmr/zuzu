# cmake/checks.cmake - source checks and developer tools.
#
#   hal-check      fail if arch code leaks into kernel/ core/ klib/ drivers/
#   sep-check      fail on includes that cross the kernel/user boundary
#   doc-check      strict docs over docs/doc-scope (@file, doxygen, clang)
#   doc-report     the same checks for one path, not yet in scope: DIR=<path>
#   analyze        rebuild the kernel under -fanalyzer into analyze/, log in analyzer.log
#   dump           objdump -D of zuzu.elf into zuzu.dump
#   docs-site      regenerate zuzu-docs pages into ZUZU_DOCS_OUT
#   links          build/zuzu.{elf,map,img} -> this build, for debuggers and habit

# Flags as text for the shell-driven checks, paths relative to the source root.
function(zuzu_rel_include_flags out)
  set(_r)
  foreach(_d IN LISTS ARGN)
    file(RELATIVE_PATH _p ${CMAKE_SOURCE_DIR} ${_d})
    if(_p STREQUAL "")
      set(_p .)
    endif()
    list(APPEND _r -I${_p})
  endforeach()
  set(${out} ${_r} PARENT_SCOPE)
endfunction()

function(zuzu_shell_defines out)
  set(_r)
  foreach(_d IN LISTS ARGN)
    if(_d MATCHES "^([A-Za-z_0-9]+)=\"(.*)\"$")
      list(APPEND _r "-D${CMAKE_MATCH_1}='\"${CMAKE_MATCH_2}\"'")
    else()
      list(APPEND _r -D${_d})
    endif()
  endforeach()
  set(${out} ${_r} PARENT_SCOPE)
endfunction()

file(RELATIVE_PATH _autoconf_rel ${CMAKE_SOURCE_DIR} ${ZUZU_KCONFIG_AUTOCONF})
zuzu_rel_include_flags(_k_inc ${ZUZU_KERNEL_INCLUDE_DIRS})
zuzu_rel_include_flags(_u_inc ${ZUZU_ABI_INCLUDE_DIRS} ${ZUZU_COMMON_INCLUDE_DIRS})
zuzu_rel_include_flags(_init_inc ${ZUZU_ABI_INCLUDE_DIRS})
zuzu_shell_defines(_k_def ${ZUZU_KERNEL_DEFINES})

# ---- hal-check / sep-check -------------------------------------------------------
add_custom_target(hal-check
  COMMAND sh scripts/hal_check.sh ${ZUZU_ARCH}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  COMMENT "Checking for arch code in neutral directories"
  VERBATIM)

get_target_property(_init_opts init COMPILE_OPTIONS)
string(REPLACE ";" "\n" _sep_k "${_k_inc}")
string(REPLACE ";" "\n" _sep_u "${_init_inc};${_init_opts}")
file(WRITE ${CMAKE_BINARY_DIR}/sep-kflags "${_sep_k}\n")
file(WRITE ${CMAKE_BINARY_DIR}/sep-uflags "${_sep_u}\n")
add_custom_target(sep-check
  COMMAND sh scripts/sep_check.sh ${CMAKE_BINARY_DIR}/sep-kflags ${CMAKE_BINARY_DIR}/sep-uflags
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  COMMENT "Checking the kernel/user include boundary"
  VERBATIM)

# ---- doc-check -------------------------------------------------------------------
# Kernel sources are checked with the kernel's flags; abi/ and common/ headers
# with the userland view of them.
set(_doc_gcc_only -Wduplicated-cond -Wduplicated-branches -Wlogical-op -fanalyzer)
set(_doc_k ${ZUZU_KERNEL_CFLAGS})
list(REMOVE_ITEM _doc_k ${_doc_gcc_only})
list(APPEND _doc_k ${_k_inc} -include ${_autoconf_rel} ${_k_def})
set(_doc_u -ffreestanding ${_u_inc} -include ${_autoconf_rel}
    "-DBOARD_LAYOUT_H='\"${ZUZU_BOARD_REL}/layout.h\"'")
string(REPLACE ";" " " _doc_k "${_doc_k}")
string(REPLACE ";" " " _doc_u "${_doc_u}")
file(WRITE ${CMAKE_BINARY_DIR}/doc-kflags "${_doc_k}")
file(WRITE ${CMAKE_BINARY_DIR}/doc-uflags "${_doc_u}")

file(STRINGS ${CMAKE_SOURCE_DIR}/docs/doc-scope _doc_scope REGEX "^[^#]")
list(TRANSFORM _doc_scope STRIP)
list(FILTER _doc_scope EXCLUDE REGEX "^$")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/docs/doc-scope)

add_custom_target(doc-check
  COMMAND ${CMAKE_COMMAND} -E env ARCH=${ZUZU_ARCH}
          sh scripts/doc_check.sh ${CMAKE_BINARY_DIR}/doc-kflags ${CMAKE_BINARY_DIR}/doc-uflags
          ${_doc_scope}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL
  COMMENT "Checking docs over docs/doc-scope"
  VERBATIM)

add_custom_target(doc-report
  COMMAND sh -c "[ -n \"$DIR\" ] || { echo 'doc-report: set DIR=<path>'; exit 1; }; \
ARCH=${ZUZU_ARCH} sh scripts/doc_check.sh '${CMAKE_BINARY_DIR}/doc-kflags' '${CMAKE_BINARY_DIR}/doc-uflags' \"$DIR\""
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL
  COMMENT "Checking docs for DIR"
  VERBATIM)

# ---- analyze -----------------------------------------------------------------------
# A from-scratch kernel build with GCC's -fanalyzer, using this build's .config.
# A report, not a gate: -Werror is dropped so findings never fail it.
set(_analyze_dir ${CMAKE_BINARY_DIR}/analyze)
add_custom_target(analyze
  COMMAND ${CMAKE_COMMAND} -E rm -rf ${_analyze_dir}
  COMMAND ${CMAKE_COMMAND} -E make_directory ${_analyze_dir}
  COMMAND ${CMAKE_COMMAND} -E copy ${ZUZU_KCONFIG_CONFIG} ${_analyze_dir}/.config
  COMMAND ${CMAKE_COMMAND} -S ${CMAKE_SOURCE_DIR} -B ${_analyze_dir} -G ${CMAKE_GENERATOR}
          -DCMAKE_TOOLCHAIN_FILE=${CMAKE_TOOLCHAIN_FILE} -DZUZU_CROSS=${ZUZU_CROSS}
          -DZUZU_ARCH=${ZUZU_ARCH} -DZUZU_BOARD=${ZUZU_BOARD} -DZUZU_ANALYZE=ON
  COMMAND sh -c "'${CMAKE_COMMAND}' --build '${_analyze_dir}' --target zuzu.elf 2>&1 | tee '${CMAKE_BINARY_DIR}/analyzer.log'"
  USES_TERMINAL
  COMMENT "Rebuilding the kernel under -fanalyzer"
  VERBATIM)

# ---- dump, docs-site, links --------------------------------------------------------
add_custom_target(dump
  COMMAND sh -c "'${CMAKE_OBJDUMP}' -D '$<TARGET_FILE:zuzu.elf>' > '${CMAKE_BINARY_DIR}/zuzu.dump'"
  DEPENDS zuzu.elf
  COMMENT "Disassembling zuzu.elf into zuzu.dump"
  VERBATIM)

set(ZUZU_DOCS_OUT ${CMAKE_SOURCE_DIR}/../zuzu-docs CACHE PATH "zuzu-docs checkout docs-site writes into")
add_custom_target(docs-site
  COMMAND sh scripts/docs_site.sh ${ZUZU_DOCS_OUT}
  WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
  USES_TERMINAL
  COMMENT "Regenerating zuzu-docs pages"
  VERBATIM)

# Only when this build lives under build/, so a build elsewhere never touches
# the source tree.
cmake_path(IS_PREFIX CMAKE_SOURCE_DIR ${CMAKE_BINARY_DIR} NORMALIZE _in_tree)
if(_in_tree)
  set(_links_dir ${CMAKE_SOURCE_DIR}/build)
  file(RELATIVE_PATH _links_rel ${_links_dir} ${CMAKE_BINARY_DIR})
  add_custom_target(links ALL
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${_links_rel}/zuzu.elf ${_links_dir}/zuzu.elf
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${_links_rel}/zuzu.map ${_links_dir}/zuzu.map
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${_links_rel}/zuzu.img ${_links_dir}/zuzu.img
    COMMAND ${CMAKE_COMMAND} -E create_symlink ${CMAKE_BINARY_DIR}/compile_commands.json
            ${CMAKE_SOURCE_DIR}/compile_commands.json
    DEPENDS img
    COMMENT "Linking build/zuzu.{elf,map,img} to ${_links_rel}"
    VERBATIM)
endif()

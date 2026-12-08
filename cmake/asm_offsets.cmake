# cmake/asm_offsets.cmake - turn asm-offsets.c's "->SYM value" markers into a header.
#
#   cmake -DIN=<asm-offsets.s> -DOUT=<asm-offsets.h> -P cmake/asm_offsets.cmake

file(STRINGS ${IN} _lines REGEX "->[A-Za-z_][A-Za-z0-9_]* -?[0-9]+")
set(_out "#ifndef ASM_OFFSETS_H\n#define ASM_OFFSETS_H\n")
foreach(_l IN LISTS _lines)
  string(REGEX MATCH "->([A-Za-z_][A-Za-z0-9_]*) (-?[0-9]+)" _ "${_l}")
  string(APPEND _out "#define ${CMAKE_MATCH_1} ${CMAKE_MATCH_2}\n")
endforeach()
string(APPEND _out "#endif\n")
file(WRITE ${OUT}.tmp "${_out}")
file(RENAME ${OUT}.tmp ${OUT})

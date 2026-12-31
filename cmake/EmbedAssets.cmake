# Usage: cmake -DROOT=<assets dir> -DOUTPUT=<file.S> -P EmbedAssets.cmake
# Writes an assembler file that pulls every asset in with .incbin plus a name table (works with GCC and Clang, x86-64 and arm64 ELF).
file(GLOB_RECURSE FILES RELATIVE "${ROOT}" "${ROOT}/tex/*" "${ROOT}/models/*" "${ROOT}/light/*" "${ROOT}/music/*")
list(SORT FILES)
set(S ".section .rodata\n")
set(T ".section .data.rel.ro,\"aw\"\n.balign 8\n.globl oodie_assets\noodie_assets:\n")
set(N 0)
foreach(F ${FILES})
  string(APPEND S ".balign 16\nasset_b${N}:\n.incbin \"${ROOT}/${F}\"\nasset_e${N}:\n.byte 0\nasset_n${N}: .asciz \"${F}\"\n")
  string(APPEND T ".quad asset_n${N}, asset_b${N}, asset_e${N}\n")
  math(EXPR N "${N}+1")
endforeach()
file(WRITE "${OUTPUT}" "// Generated. Do not edit.\n${S}${T}.quad 0, 0, 0\n.section .note.GNU-stack,\"\",%progbits\n")

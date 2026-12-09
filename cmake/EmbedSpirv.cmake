# Usage: cmake -DINPUT=<file.spv> -DOUTPUT=<file.h> -DNAME=<symbol> -P EmbedSpirv.cmake
# Turns a SPIR-V binary into a C++ byte array so no asset loading is needed (desktop and Android alike).
file(READ "${INPUT}" HEX_CONTENT HEX)
string(REGEX REPLACE "([0-9a-f][0-9a-f])" "0x\\1," BYTES "${HEX_CONTENT}")
file(WRITE "${OUTPUT}"
"// Generated from ${INPUT}. Do not edit.\n#pragma once\n#include <cstddef>\n#include <cstdint>\nalignas(4) static const uint8_t ${NAME}[] = {${BYTES}};\nstatic const size_t ${NAME}_size = sizeof(${NAME});\n")

#include "map_asset.h"

// OODIE_MAP_GLB_PATH is the absolute path of assets/map.glb, set by CMake. ELF targets only (Linux, Android).
__asm__(
    ".section .rodata\n"
    ".balign 16\n"
    ".global oodie_map_glb_begin\n"
    "oodie_map_glb_begin:\n"
    ".incbin \"" OODIE_MAP_GLB_PATH "\"\n"
    ".global oodie_map_glb_end\n"
    "oodie_map_glb_end:\n"
    ".byte 0\n"
    ".previous\n");

extern "C" const uint8_t oodie_map_glb_begin[];
extern "C" const uint8_t oodie_map_glb_end[];

const uint8_t* mapGlbData() { return oodie_map_glb_begin; }
size_t mapGlbSize() { return (size_t)(oodie_map_glb_end - oodie_map_glb_begin); }

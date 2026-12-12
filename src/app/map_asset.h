#pragma once
#include <cstddef>
#include <cstdint>

// The cave map (assets/map.glb), linked into the binary with the assembler's .incbin (too big for a C array).
const uint8_t* mapGlbData();
size_t mapGlbSize();

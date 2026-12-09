#pragma once
#include <cstddef>
#include <cstdint>

// The gorilla model, embedded in the binary at build time (assets/gorilla.glb).
const uint8_t* gorillaGlbData();
size_t gorillaGlbSize();

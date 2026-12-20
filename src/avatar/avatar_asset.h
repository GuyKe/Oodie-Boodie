#pragma once
#include <cstddef>
#include <cstdint>

// The gorilla model, embedded in the binary at build time (assets/playermodel.glb).
const uint8_t* gorillaGlbData();
size_t gorillaGlbSize();

#include <string>

#include "render/gltf_model.h"

// Loads the embedded player model (assets/playermodel.glb).
bool loadGorillaModel(GltfSkinnedModel& out, std::string* error);

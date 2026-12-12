#pragma once
#include <cstddef>
#include <cstdint>

// The gorilla model, embedded in the binary at build time (assets/playermodel.glb).
const uint8_t* gorillaGlbData();
size_t gorillaGlbSize();

#include <string>

#include "render/gltf_model.h"

// Loads the embedded player model and paints the dog's face (assets/dogface.jpg) onto the face patch
// (material "Head_Material.006"), mapping it flat across the patch from the front. If the model has no such
// patch (a different export) it is left as authored.
bool loadGorillaModel(GltfSkinnedModel& out, std::string* error);

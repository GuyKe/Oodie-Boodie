#include "avatar_asset.h"

#include <algorithm>

#include "gorilla_glb.h"

const uint8_t* gorillaGlbData() { return gorilla_glb; }
size_t gorillaGlbSize() { return gorilla_glb_size; }

bool loadGorillaModel(GltfSkinnedModel& out, std::string* error) {
    if (!loadSkinnedGlb(gorillaGlbData(), gorillaGlbSize(), out, error)) return false;
    return true;
}

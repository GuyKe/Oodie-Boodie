#include "avatar_asset.h"

#include <algorithm>

#include "dogface_jpg.h"
#include "gorilla_glb.h"

const uint8_t* gorillaGlbData() { return gorilla_glb; }
size_t gorillaGlbSize() { return gorilla_glb_size; }

namespace {
constexpr const char* kFacePatchMaterial = "Head_Material.006";

void paintDogFace(GltfSkinnedModel& m) {
    int mat = -1;
    for (size_t i = 0; i < m.materials.size(); ++i)
        if (m.materials[i].name == kFacePatchMaterial) mat = (int)i;
    if (mat < 0) return;
    GltfImage img;
    if (!decodeImage(dogface_jpg, dogface_jpg_size, img)) return;
    // New image slot: the old texture is shared with other materials (the chest patch), which must keep it.
    m.images.push_back(std::move(img));
    m.materials[mat].baseColorImage = (int)m.images.size() - 1;
    m.materials[mat].clampToEdge = true;
    // The patch's own UVs are arbitrary (it was one flat colour), so project the photo flat from the front (+Z):
    // x -> u, y -> v, stretched over the patch's bounding box.
    glm::vec2 lo(1e9f), hi(-1e9f);
    for (const GltfPrimitive& p : m.primitives) {
        if (p.material != mat) continue;
        for (uint32_t i = p.firstIndex; i < p.firstIndex + p.indexCount; ++i) {
            const glm::vec3& v = m.vertices[m.indices[i]].pos;
            lo = glm::min(lo, glm::vec2(v.x, v.y));
            hi = glm::max(hi, glm::vec2(v.x, v.y));
        }
    }
    const glm::vec2 ext = glm::max(hi - lo, glm::vec2(1e-4f));
    for (const GltfPrimitive& p : m.primitives) {
        if (p.material != mat) continue;
        for (uint32_t i = p.firstIndex; i < p.firstIndex + p.indexCount; ++i) {
            SkinVertex& v = m.vertices[m.indices[i]];
            v.uv = {(v.pos.x - lo.x) / ext.x, 1.0f - (v.pos.y - lo.y) / ext.y};
        }
    }
}
}  // namespace

bool loadGorillaModel(GltfSkinnedModel& out, std::string* error) {
    if (!loadSkinnedGlb(gorillaGlbData(), gorillaGlbSize(), out, error)) return false;
    paintDogFace(out);
    return true;
}

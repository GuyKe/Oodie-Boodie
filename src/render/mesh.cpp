#include "mesh.h"

#include <cstring>

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_JPEG
#define STBI_ONLY_PNG
#include "stb/stb_image.h"

extern "C" {
struct AssetRow { const char* name; const uint8_t* begin; const uint8_t* end; };
extern const AssetRow oodie_assets[];
}

void MeshData::append(const MeshData& o) {
    const uint32_t b = (uint32_t)v.size();
    v.insert(v.end(), o.v.begin(), o.v.end());
    for (uint32_t i : o.solid) solid.push_back(b + i);
    for (uint32_t i : o.blend) blend.push_back(b + i);
}

bool decodeImage(const uint8_t* data, size_t size, Image& out) {
    int w, h, c;
    uint8_t* px = stbi_load_from_memory(data, (int)size, &w, &h, &c, 4);
    if (!px) return false;
    out.w = w;
    out.h = h;
    out.rgba.assign(px, px + (size_t)w * h * 4);
    stbi_image_free(px);
    return true;
}

Asset findAsset(const std::string& name) {
    for (const AssetRow* r = oodie_assets; r->name; ++r)
        if (name == r->name) return {r->begin, (size_t)(r->end - r->begin)};
    return {};
}

bool inflateAsset(const Asset& a, std::vector<uint8_t>& out) {
    if (!a) return false;
    int n = 0;
    char* p = stbi_zlib_decode_malloc((const char*)a.data, (int)a.size, &n);
    if (!p) return false;
    out.assign((uint8_t*)p, (uint8_t*)p + n);
    std::free(p);
    return true;
}

bool loadSkinModel(const uint8_t* d, size_t size, SkinModel& m) {
    uint32_t n[3];
    if (!d || size < 16 || std::memcmp(d, "OMD1", 4)) return false;
    std::memcpy(n, d + 4, 12);
    const size_t need = 16 + (size_t)n[0] * 52 + (size_t)n[1] * 52 + (size_t)n[2] * 4;
    if (size != need) return false;
    const uint8_t* p = d + 16;
    for (uint32_t i = 0; i < n[0]; ++i, p += 52) {
        SkinModel::Bone b;
        char nm[25] = {};
        std::memcpy(nm, p, 24);
        b.name = nm;
        std::memcpy(&b.parent, p + 24, 4);
        std::memcpy(&b.head, p + 28, 12);
        std::memcpy(&b.tail, p + 40, 12);
        m.bones.push_back(b);
    }
    m.v.resize(n[1]);
    std::memcpy(m.v.data(), p, (size_t)n[1] * 52);
    p += (size_t)n[1] * 52;
    m.idx.resize(n[2]);
    std::memcpy(m.idx.data(), p, (size_t)n[2] * 4);
    for (uint32_t i : m.idx) if (i >= n[1]) return false;
    for (const SkinVertex& v : m.v) for (uint8_t j : v.joints) if (j >= n[0]) return false;
    return true;
}

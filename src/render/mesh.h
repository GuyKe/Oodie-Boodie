#pragma once
#include <cstdint>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

struct Vertex {
    glm::vec3 pos;
    int8_t n[4];        // unit normal
    glm::vec2 uv;
    uint8_t color[4];   // tint; a = opacity (blended geometry only)
    uint8_t mat[4];     // layer; solid: glow / 32, metalness; blended: bit 0 additive, bit 1 unlit
};
static_assert(sizeof(Vertex) == 32, "Vertex is uploaded as-is");

struct MeshData {
    std::vector<Vertex> v;
    std::vector<uint32_t> solid;   // opaque, lit
    std::vector<uint32_t> blend;   // decals, glass, light cones, text: drawn after everything opaque
    void clear() { v.clear(); solid.clear(); blend.clear(); }
    bool empty() const { return v.empty(); }
    void append(const MeshData& o);
};

struct Image {
    int w = 0, h = 0;
    std::vector<uint8_t> rgba;
};
bool decodeImage(const uint8_t* data, size_t size, Image& out);   // JPEG or PNG

// A skinned character (assets/models/*.omdl, see tools/convert_models.py). Bones rest as pure translations: a bone's skin matrix is
// its posed world matrix times translate(-rest head).
struct SkinVertex {
    glm::vec3 pos, normal;
    glm::vec2 uv;
    uint8_t joints[4];
    float weights[4];
};
static_assert(sizeof(SkinVertex) == 52, "SkinVertex is uploaded as-is");
struct SkinModel {
    struct Bone { std::string name; int parent; glm::vec3 head, tail; };
    std::vector<Bone> bones;
    std::vector<SkinVertex> v;
    std::vector<uint32_t> idx;
    int find(const char* name) const { for (size_t i = 0; i < bones.size(); ++i) if (bones[i].name == name) return (int)i; return -1; }
};
bool loadSkinModel(const uint8_t* data, size_t size, SkinModel& out);

// Files compiled into the binary (everything under assets/tex, assets/models and assets/light).
struct Asset { const uint8_t* data = nullptr; size_t size = 0; explicit operator bool() const { return data != nullptr; } };
Asset findAsset(const std::string& name);                              // e.g. "tex/font.png"
bool inflateAsset(const Asset& a, std::vector<uint8_t>& out);          // zlib

#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <cstdint>
#include <string>
#include <vector>

// CPU-side copy of a skinned glTF/GLB model (first skinned mesh only). Textures are decoded to RGBA8.
struct SkinVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
    uint8_t joints[4];  // indices into GltfSkinnedModel::joints
    float weights[4];
};
static_assert(sizeof(SkinVertex) == 52, "SkinVertex is uploaded as-is");

struct GltfImage {
    int width = 0, height = 0;
    std::vector<uint8_t> rgba;
};
struct GltfMaterial {
    std::string name;
    int baseColorImage = -1;
    bool clampToEdge = false;
    glm::vec4 baseColor{1.0f};   // baseColorFactor (linear)
    glm::vec3 emissive{0.0f};    // emissiveFactor * KHR_materials_emissive_strength
    bool doubleSided = false;
};
struct GltfPrimitive {
    std::string materialName;
    uint32_t firstIndex = 0, indexCount = 0;
    int material = -1;
    uint32_t flippedTriangles = 0;  // triangles the loader reversed to agree with the normals
    bool collide = true;            // used for collision (scenery such as grass blades is draw-only)
    bool object = false;            // a movable object (Snappy): drawn with a per-frame matrix, not with the static level
};
struct GltfNode {
    std::string name;
    int parent = -1;
    glm::vec3 t{0.0f};
    glm::quat r{1.0f, 0.0f, 0.0f, 0.0f};
    glm::vec3 s{1.0f};
};

struct GltfSkinnedModel {
    std::vector<SkinVertex> vertices;
    std::vector<uint32_t> indices;  // absolute vertex indices
    std::vector<GltfPrimitive> primitives;
    std::vector<GltfMaterial> materials;
    std::vector<GltfImage> images;
    std::vector<GltfNode> nodes;
    std::vector<int> joints;            // skin joint -> node index
    std::vector<glm::mat4> inverseBind; // per joint
    int findNode(const std::string& name) const {
        for (size_t i = 0; i < nodes.size(); ++i)
            if (nodes[i].name == name) return (int)i;
        return -1;
    }
};

bool loadSkinnedGlb(const uint8_t* data, size_t size, GltfSkinnedModel& out, std::string* error);

// A static (unskinned) scene: every mesh node merged into one vertex/index set in world space.
struct StaticVertex {
    glm::vec3 pos;
    glm::vec3 normal;
    glm::vec2 uv;
};
static_assert(sizeof(StaticVertex) == 32, "StaticVertex is uploaded as-is");

struct GltfStaticModel {
    std::vector<StaticVertex> vertices;
    std::vector<uint32_t> indices;  // absolute vertex indices, triangle lists
    std::vector<GltfPrimitive> primitives;
    std::vector<GltfMaterial> materials;
    std::vector<GltfImage> images;  // only the ones a material uses are decoded
};

bool loadStaticGlb(const uint8_t* data, size_t size, GltfStaticModel& out, std::string* error);

// Decode a JPEG/PNG from memory to RGBA8.
bool decodeImage(const uint8_t* data, size_t size, GltfImage& out);

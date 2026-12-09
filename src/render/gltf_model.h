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
};
struct GltfPrimitive {
    std::string materialName;
    uint32_t firstIndex = 0, indexCount = 0;
    int material = -1;
    uint32_t flippedTriangles = 0;  // triangles the loader reversed to agree with the normals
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

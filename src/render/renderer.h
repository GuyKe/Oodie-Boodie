#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "avatar_draw.h"
#include "decor/decor.h"
#include "gltf_model.h"
#include "vk_context.h"

enum MeshId { MESH_SPHERE = 0, MESH_CUBE, MESH_QUAD, MESH_COUNT };

struct DrawItem {
    MeshId mesh;
    glm::mat4 model;
    glm::vec4 color;  // linear RGB (framebuffer is sRGB)
    bool grid = false;
};

// A planar mirror: the reflection of the avatar (and worn cosmetics) is drawn through this rectangle.
struct MirrorSetup {
    bool enabled = false;
    glm::vec3 center{0}, right{0, 0, 1}, up{0, 1, 0}, normal{1, 0, 0};  // normal faces the room
    float halfW = 1.0f, halfH = 1.0f;
};

constexpr int kMaxLights = 6;
// Extra light added on top of the textures. Negative radius = vertical pool around (x, z) starting at y.
struct LightSetup {
    glm::vec4 posRadius{0};
    glm::vec4 colorIntensity{0};  // rgb, w = intensity (0 = off)
    glm::vec4 cone{0};            // xyz = direction, w = cos(half angle): a spotlight (w = 0: a plain point light)
};

struct SceneFrame {
    glm::mat4 viewProj[2];
    glm::vec4 clear{0.05f, 0.1f, 0.2f, 1.0f};
    glm::vec3 lightDir{0.4f, 1.0f, 0.3f};
    float dark = 0.0f;       // 0 normal .. ~0.9 horror: ambient light fades out and fog closes in
    std::vector<DrawItem> draws;
    bool drawLevel = false;  // draw the decor (and the map uploaded with Renderer::initLevel, if any); false = the gray-box test level
    int zone = 0;            // which static decor mesh (Renderer::initDecor) is drawn
    AvatarDraw avatar;       // skinned character, drawn after the static geometry when visible
    glm::vec3 eyePos[2]{};   // world-space eye positions (the mirror needs them)
    MirrorSetup mirror;
    LightSetup lights[kMaxLights];
    bool objectVisible = false;      // draw the level's movable object (Snappy) with objectModel
    glm::mat4 objectModel{1.0f};
    glm::vec4 beamColor{0};  // rgb light colour * intensity of the shaft drawn by initBeam
    DecorMesh hats;          // worn cosmetics in world space; only ever drawn in the mirror
};

// Draws both eyes in a single pass using Vulkan multiview into a 2-layer array image.
class Renderer {
public:
    bool init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& arrayImages);
    // Upload the skinned character (mesh, skeleton data stays CPU side, textures with mipmaps). Optional.
    bool initAvatar(const GltfSkinnedModel& model);
    // Upload the static map (one draw per primitive, textures with mipmaps). Optional; drawn when SceneFrame::drawLevel.
    bool initLevel(const GltfStaticModel& model);
    // Scenery made of palette-coloured boxes and text. `staticMesh` is uploaded once; a dynamic mesh of up to
    // dynVertexCap vertices can be replaced at any time with updateDynamicDecor (applied before the next frame).
    // Call after initLevel and initAvatar (the mirror pipelines need both).
    // Each zone is its own static mesh; only SceneFrame::zone is drawn (the rest cost nothing).
    bool initDecor(const GltfImage& palette, const std::vector<DecorMesh>& zones, uint32_t dynVertexCap, uint32_t dynIndexCap);
    void updateDynamicDecor(const DecorMesh& mesh);
    // A shaft of light drawn additively after everything else (vertices + indices in mesh.solid). Needs initDecor first.
    bool initBeam(const DecorMesh& mesh, float yBottom, float yTop);
    // Records, submits (does not wait). The previous frame's fence is waited on first.
    void render(uint32_t imageIndex, const SceneFrame& scene);
    void shutdown();

private:
    struct Mesh {
        uint32_t firstIndex = 0;
        int32_t vertexOffset = 0;
        uint32_t indexCount = 0;
    };
    struct Vertex {
        glm::vec3 pos;
        glm::vec3 normal;
    };

    struct GpuTexture {
        VkImage image = VK_NULL_HANDLE;
        VkDeviceMemory memory = VK_NULL_HANDLE;
        VkImageView view = VK_NULL_HANDLE;
        VkSampler sampler = VK_NULL_HANDLE;
    };
    struct AvatarPrim {
        uint32_t firstIndex, indexCount;
        int materialSet;  // index into avatarSets_, or -1
        bool isHead;
        bool isFur = false;
    };

    bool createMeshes();
    VkPipeline makePipeline(VkShaderModule vs, VkShaderModule fs, const VkPipelineVertexInputStateCreateInfo& vi, VkPipelineLayout layout,
                            VkCullModeFlags cull = VK_CULL_MODE_BACK_BIT, bool additive = false);
    bool ensureLevelPipeline();
    struct DecorSlot {
        VkContext::Buffer vb, ib;
        uint32_t vcap = 0, icap = 0, solidCount = 0, glowFirst = 0, glowCount = 0;
    };
    bool createDecorSlot(DecorSlot& slot, uint32_t vcap, uint32_t icap);
    // Copies a mesh in (clamped to the slot's capacity); `mirror` reflects it across that plane first.
    void writeDecorSlot(DecorSlot& slot, const DecorMesh& mesh, const MirrorSetup* mirror);
    void drawDecorSlot(const DecorSlot& slot);
    bool ensureTexturedLayout();  // set 1 (one sampled texture) + pipeline layout shared by the avatar and the level
    bool createTexture(const GltfImage& img, bool clampToEdge, GpuTexture& out);
    VkShaderModule makeShader(const uint8_t* code, size_t size);

    VkContext* ctx_ = nullptr;
    VkFormat format_{};
    VkExtent2D extent_{};
    VkRenderPass renderPass_ = VK_NULL_HANDLE;
    VkPipelineLayout pipelineLayout_ = VK_NULL_HANDLE;
    VkPipeline pipeline_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout setLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool descPool_ = VK_NULL_HANDLE;
    VkDescriptorSet descSet_ = VK_NULL_HANDLE;
    VkCommandPool cmdPool_ = VK_NULL_HANDLE;
    VkCommandBuffer cmd_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
    bool fenceInFlight_ = false;

    VkImage depthImage_ = VK_NULL_HANDLE;
    VkDeviceMemory depthMemory_ = VK_NULL_HANDLE;
    VkImageView depthView_ = VK_NULL_HANDLE;
    std::vector<VkImageView> colorViews_;
    std::vector<VkFramebuffer> framebuffers_;

    VkContext::Buffer vertexBuf_, indexBuf_, uniformBuf_, jointBuf_;

    // skinned avatar
    bool avatarReady_ = false;
    VkDescriptorSetLayout texSetLayout_ = VK_NULL_HANDLE;
    VkDescriptorPool texPool_ = VK_NULL_HANDLE;
    VkPipelineLayout skinLayout_ = VK_NULL_HANDLE;
    VkPipeline skinPipeline_ = VK_NULL_HANDLE;
    VkContext::Buffer avVertexBuf_, avIndexBuf_;
    std::vector<GpuTexture> avTextures_;
    std::vector<VkDescriptorSet> avatarSets_;
    std::vector<AvatarPrim> avPrims_;
    // static level
    struct LevelPrim {
        uint32_t firstIndex, indexCount;
        int materialSet;
        glm::vec4 color;
        glm::vec3 emissive;
        bool object;
    };
    bool levelReady_ = false;
    VkDescriptorPool levelPool_ = VK_NULL_HANDLE;
    VkPipeline levelPipeline_ = VK_NULL_HANDLE;
    VkContext::Buffer lvVertexBuf_, lvIndexBuf_;
    std::vector<GpuTexture> lvTextures_;
    std::vector<VkDescriptorSet> levelSets_;
    std::vector<LevelPrim> lvPrims_;
    // decor (procedural scenery) and the mirror
    bool decorReady_ = false;
    VkDescriptorPool decorPool_ = VK_NULL_HANDLE;
    VkDescriptorSet decorSet_ = VK_NULL_HANDLE;
    GpuTexture decorPalette_;
    std::vector<DecorSlot> zoneDecor_;
    DecorSlot dynDecor_, hatDecor_;
    DecorMesh pendingDyn_;
    bool pendingDynValid_ = false;
    VkPipeline levelMirrorPipeline_ = VK_NULL_HANDLE, skinMirrorPipeline_ = VK_NULL_HANDLE, beamPipeline_ = VK_NULL_HANDLE;
    DecorSlot beamDecor_;
    float beamY_[2] = {0, 1};
    Mesh meshes_[MESH_COUNT];
};

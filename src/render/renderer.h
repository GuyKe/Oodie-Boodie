#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "avatar_draw.h"
#include "gltf_model.h"
#include "vk_context.h"

enum MeshId { MESH_SPHERE = 0, MESH_CUBE, MESH_QUAD, MESH_COUNT };

struct DrawItem {
    MeshId mesh;
    glm::mat4 model;
    glm::vec4 color;  // linear RGB (framebuffer is sRGB)
    bool grid = false;
};

struct SceneFrame {
    glm::mat4 viewProj[2];
    glm::vec4 clear{0.05f, 0.1f, 0.2f, 1.0f};
    glm::vec3 lightDir{0.4f, 1.0f, 0.3f};
    std::vector<DrawItem> draws;
    bool drawLevel = false;  // draw the map uploaded with Renderer::initLevel (replaces the gray-box floor/boxes)
    AvatarDraw avatar;       // skinned character, drawn after the static geometry when visible
};

// Draws both eyes in a single pass using Vulkan multiview into a 2-layer array image.
class Renderer {
public:
    bool init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& arrayImages);
    // Upload the skinned character (mesh, skeleton data stays CPU side, textures with mipmaps). Optional.
    bool initAvatar(const GltfSkinnedModel& model);
    // Upload the static map (one draw per primitive, textures with mipmaps). Optional; drawn when SceneFrame::drawLevel.
    bool initLevel(const GltfStaticModel& model);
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
    };

    bool createMeshes();
    VkPipeline makePipeline(VkShaderModule vs, VkShaderModule fs, const VkPipelineVertexInputStateCreateInfo& vi, VkPipelineLayout layout,
                            VkCullModeFlags cull = VK_CULL_MODE_BACK_BIT);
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
    };
    bool levelReady_ = false;
    VkDescriptorPool levelPool_ = VK_NULL_HANDLE;
    VkPipeline levelPipeline_ = VK_NULL_HANDLE;
    VkContext::Buffer lvVertexBuf_, lvIndexBuf_;
    std::vector<GpuTexture> lvTextures_;
    std::vector<VkDescriptorSet> levelSets_;
    std::vector<LevelPrim> lvPrims_;
    Mesh meshes_[MESH_COUNT];
};

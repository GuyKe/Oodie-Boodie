#pragma once
#include <glm/glm.hpp>
#include <vector>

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
};

// Draws both eyes in a single pass using Vulkan multiview into a 2-layer array image.
class Renderer {
public:
    bool init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& arrayImages);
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

    bool createMeshes();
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

    VkContext::Buffer vertexBuf_, indexBuf_, uniformBuf_;
    Mesh meshes_[MESH_COUNT];
};

#pragma once
#include <functional>
#include <glm/glm.hpp>
#include <memory>
#include <vector>

#include "mesh.h"
#include "vk_context.h"

constexpr int kMaxJoints = 40, kMaxChars = 36, kDynLights = 4;
enum ModelId { MODEL_HUSK, MODEL_PLUSH, MODEL_PLAYER, MODEL_NEEDLE, MODEL_ROBOT, MODEL_HERO, MODEL_POLARITY, MODEL_REGENT, MODEL_PLUSHIE, MODEL_COUNT };
constexpr int kRigged = MODEL_PLUSHIE;   // the plushie is one piece: no skeleton to pose
constexpr int kSkinsPerModel = 6;
extern const char* const kModelNames[MODEL_COUNT];
extern const char* const kSkinNames[MODEL_COUNT][kSkinsPerModel];

struct CharDraw {
    int model = MODEL_PLAYER, skin = 0;
    glm::mat4 joints[kMaxJoints];
    float scale = 1;           // how large the joints draw the model
    glm::vec4 wound{0};        // where it is torn open (world) and how far the blood soaks around it
    glm::vec3 center{0};
    float radius = 1.6f;
    glm::vec3 tint{1};
    float glow = 1.0f, fuzz = 0.5f, blood = 0, wet = 0;
    bool inWorld = true, inMirror = true;
    int room = -1;               // skipped when that room cannot be seen
};
struct MirrorRect {
    bool enabled = false;
    glm::vec3 center{0}, right{1, 0, 0}, up{0, 1, 0}, normal{0, 0, 1};
    float halfW = 1, halfH = 1;
    int room = -1;               // the static geometry reflected in it
};
struct DynLight { glm::vec3 pos{0}; float radius = 8; glm::vec3 color{1}; float intensity = 0; glm::vec3 dir{0, -1, 0}; float cosHalf = 0; };

// Baked lighting: irradiance (sqrt encoded, / 4) + how directional it is, and the main direction, on a regular grid.
struct LightVolume {
    glm::ivec3 n{0};
    glm::vec3 origin{0};         // position of node 0
    float step = 0.5f;
    std::vector<uint8_t> col, dir;   // RGBA8 each
};
struct Chunk { int roomA = -1, roomB = -1; glm::vec3 lo{0}, hi{0}; uint32_t solidFirst = 0, solidCount = 0, blendFirst = 0, blendCount = 0; bool fine = false; };
constexpr float kFineDist = 15.0f;   // small things are skipped beyond this
struct ZoneMesh { MeshData mesh; std::vector<Chunk> chunks; const LightVolume* light = nullptr; };

struct SceneFrame {
    glm::mat4 viewProj[2];
    glm::vec3 eye[2]{};
    int zone = 0;
    glm::vec4 fog{0.01f, 0.012f, 0.014f, 0.02f};
    float power = 1, time = 0, exposure = 1.25f;
    glm::vec3 look{0, 0, 1};            // where the head points
    float fear = 0;
    glm::vec4 mood{0};                  // horror grade, mist density, mist height, film grain
    glm::vec4 dark{0};                  // centre and radius of what the mains still light (radius 0: everything)
    std::vector<uint8_t> roomVisible;   // empty: everything
    std::vector<CharDraw> chars;
    DynLight lights[kDynLights];
    MirrorRect mirror;
};
struct RenderStats { uint32_t triangles = 0, draws = 0, chunks = 0; };

// Forward renderer: both eyes in one multiview pass with 4x MSAA resolved in place.
class Renderer {
public:
    bool init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& arrayImages);
    bool loadAssets();                                       // textures and characters from the embedded files
    bool setZones(const std::vector<ZoneMesh>& zones);       // uploads every map once
    void updateDynamic(MeshData&& m) { pending_ = std::move(m); pendingValid_ = true; }
    void render(uint32_t imageIndex, const SceneFrame& scene);
    void shutdown();
    const RenderStats& stats() const { return stats_; }

private:
    struct Tex { VkImage image = VK_NULL_HANDLE; VkDeviceMemory mem = VK_NULL_HANDLE; VkImageView view = VK_NULL_HANDLE; };
    struct Zone { VkContext::Buffer vb, ib; std::vector<Chunk> chunks; uint32_t blendBase = 0; Tex col, dir; VkDescriptorSet set = VK_NULL_HANDLE; glm::vec3 volMin, volInv; };
    struct Model { VkContext::Buffer vb, ib; uint32_t indices = 0; VkDescriptorSet sets[kSkinsPerModel]{}; };
    struct Pipes { VkPipeline world, blend, skin; };
    bool attachment(VkFormat f, VkImageUsageFlags usage, VkImageAspectFlags aspect, Tex& out);
    bool texture(const std::vector<Image>& layers, VkFormat f, bool mips, bool array, Tex& out, int depth = 0);
    bool pipelines();
    VkPipeline pipeline(VkShaderModule vs, VkShaderModule fs, bool skin, bool blend, bool mirror);
    VkShaderModule shader(const uint8_t* code, size_t size);
    void submitNow(const std::function<void(VkCommandBuffer)>& f);
    void free(Tex& t);
    void drawScene(const SceneFrame& s, bool mirror);

    VkContext* ctx_ = nullptr;
    VkFormat format_{};
    VkExtent2D extent_{};
    VkSampleCountFlagBits samples_ = VK_SAMPLE_COUNT_4_BIT;
    VkRenderPass pass_ = VK_NULL_HANDLE;
    VkDescriptorSetLayout set0_ = VK_NULL_HANDLE, set1_ = VK_NULL_HANDLE;
    VkPipelineLayout layout_ = VK_NULL_HANDLE;
    VkDescriptorPool pool_ = VK_NULL_HANDLE;
    VkSampler repeat_ = VK_NULL_HANDLE, clamp_ = VK_NULL_HANDLE;
    Pipes pipes_[2]{};
    VkCommandPool cmdPool_ = VK_NULL_HANDLE;
    VkCommandBuffer cmd_ = VK_NULL_HANDLE;
    VkFence fence_ = VK_NULL_HANDLE;
    bool inFlight_ = false;
    Tex msColor_, depth_;
    std::vector<VkImageView> views_;
    std::vector<VkFramebuffer> fbs_;
    VkContext::Buffer ubo_, joints_, dynVb_, dynIb_;
    uint32_t jointStride_ = 0, dynSolid_ = 0, dynBlend_ = 0;
    MeshData pending_;
    bool pendingValid_ = false;
    Tex matCol_, matNrm_, globe_, globeD_, decals_, font_;
    std::vector<Tex> charTex_;
    Model models_[MODEL_COUNT];
    std::vector<Zone> zones_;
    RenderStats stats_;
};

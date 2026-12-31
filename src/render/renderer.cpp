#include "renderer.h"

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <thread>

#include "blend_frag_spv.h"
#include "common/log.h"
#include "materials.h"
#include "skin_frag_spv.h"
#include "skin_vert_spv.h"
#include "world_frag_spv.h"
#include "world_vert_spv.h"

using glm::vec3;
using glm::vec4;

const char* const kModelNames[MODEL_COUNT] = {"husk", "plush", "player", "needle", "robot", "hero", "polarity", "regent", "plushie"};
const char* const kSkinNames[MODEL_COUNT][kSkinsPerModel] = {{"rust", "moss", "ash", "-", "-", "-"}, {"crimson", "black", "mould", "-", "-", "-"}, {"brown", "charcoal", "blue", "dummy", "-", "-"}, {"rag", "ash", "rust", "-", "-", "-"},
    {"amber", "crimson", "cobalt", "jade", "ghost", "midnight"}, {"azure", "void", "solar", "crimson", "-", "-"},
    {"verdigris", "graphite", "ivory", "-", "-", "-"}, {"crimson", "obsidian", "pearl", "-", "-", "-"}, {"crimson", "black", "teal", "mould", "-", "-"}};

namespace {
constexpr uint32_t kDynVerts = 140000, kDynIndices = 360000;
constexpr VkFormat kDepth = VK_FORMAT_D32_SFLOAT;
struct Ubo {
    glm::mat4 viewProj[2];
    vec4 eye[2], fog, misc, volMin, volInv, mirC, mirR, mirU, mirN, lightPos[kDynLights], lightCol[kDynLights], lightCone[kDynLights], view, mood, dark;
};
struct Push { vec4 tint, params, wound; };
#define VKT(x) do { const VkResult r_ = (x); if (r_ != VK_SUCCESS) { LOGE("%s failed (%d)", #x, (int)r_); return false; } } while (0)

bool outside(const glm::mat4 vp[2], const vec3& lo, const vec3& hi) {   // true when both eyes miss the box
    for (int e = 0; e < 2; ++e) {
        int out[5] = {};
        for (int i = 0; i < 8; ++i) {
            const vec4 p = vp[e] * vec4((i & 1) ? hi.x : lo.x, (i & 2) ? hi.y : lo.y, (i & 4) ? hi.z : lo.z, 1);
            out[0] += p.x < -p.w; out[1] += p.x > p.w; out[2] += p.y < -p.w; out[3] += p.y > p.w; out[4] += p.w < 0.02f;
        }
        bool cull = false;
        for (int o : out) cull |= o == 8;
        if (!cull) return false;
    }
    return true;
}
}  // namespace

VkShaderModule Renderer::shader(const uint8_t* code, size_t size) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = size;
    ci.pCode = reinterpret_cast<const uint32_t*>(code);
    VkShaderModule m = VK_NULL_HANDLE;
    vkCreateShaderModule(ctx_->device, &ci, nullptr, &m);
    return m;
}

void Renderer::free(Tex& t) {
    if (t.view) vkDestroyImageView(ctx_->device, t.view, nullptr);
    if (t.image) vkDestroyImage(ctx_->device, t.image, nullptr);
    if (t.mem) vkFreeMemory(ctx_->device, t.mem, nullptr);
    t = Tex{};
}

bool Renderer::attachment(VkFormat f, VkImageUsageFlags usage, VkImageAspectFlags aspect, Tex& out) {
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = f;
    ci.extent = {extent_.width, extent_.height, 1};
    ci.mipLevels = 1;
    ci.arrayLayers = 2;
    ci.samples = samples_;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = usage | VK_IMAGE_USAGE_TRANSIENT_ATTACHMENT_BIT;
    VKT(vkCreateImage(ctx_->device, &ci, nullptr, &out.image));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(ctx_->device, out.image, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    // tile memory only, where the GPU offers it: these never leave the tiler
    mai.memoryTypeIndex = ctx_->findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_LAZILY_ALLOCATED_BIT | VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mai.memoryTypeIndex == UINT32_MAX) mai.memoryTypeIndex = ctx_->findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKT(vkAllocateMemory(ctx_->device, &mai, nullptr, &out.mem));
    VKT(vkBindImageMemory(ctx_->device, out.image, out.mem, 0));
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = out.image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    vi.format = f;
    vi.subresourceRange = {aspect, 0, 1, 0, 2};
    VKT(vkCreateImageView(ctx_->device, &vi, nullptr, &out.view));
    return true;
}

void Renderer::submitNow(const std::function<void(VkCommandBuffer)>& f) {
    VkCommandBufferAllocateInfo ai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ai.commandPool = cmdPool_;
    ai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ai.commandBufferCount = 1;
    VkCommandBuffer c;
    vkAllocateCommandBuffers(ctx_->device, &ai, &c);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(c, &bi);
    f(c);
    vkEndCommandBuffer(c);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &c;
    vkQueueSubmit(ctx_->queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(ctx_->queue);
    vkFreeCommandBuffers(ctx_->device, cmdPool_, 1, &c);
}

// layers: all the same size. depth > 0: one 3D image whose slices are the layers.
bool Renderer::texture(const std::vector<Image>& L, VkFormat f, bool mips, bool array, Tex& out, int depth) {
    if (L.empty() || !L[0].w) return false;
    const uint32_t w = (uint32_t)L[0].w, h = (uint32_t)L[0].h, n = depth ? 1u : (uint32_t)L.size();
    uint32_t levels = 1;
    if (mips) while ((std::max(w, h) >> levels) > 0) ++levels;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = depth ? VK_IMAGE_TYPE_3D : VK_IMAGE_TYPE_2D;
    ci.format = f;
    ci.extent = {w, h, depth ? (uint32_t)depth : 1u};
    ci.mipLevels = levels;
    ci.arrayLayers = n;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.tiling = VK_IMAGE_TILING_OPTIMAL;
    ci.usage = VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | (levels > 1 ? VK_IMAGE_USAGE_TRANSFER_SRC_BIT : 0);
    VKT(vkCreateImage(ctx_->device, &ci, nullptr, &out.image));
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(ctx_->device, out.image, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = ctx_->findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VKT(vkAllocateMemory(ctx_->device, &mai, nullptr, &out.mem));
    VKT(vkBindImageMemory(ctx_->device, out.image, out.mem, 0));
    size_t total = 0;
    for (const Image& i : L) total += i.rgba.size();
    VkContext::Buffer st;
    if (!ctx_->createHostBuffer(total, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, st)) return false;
    size_t o = 0;
    for (const Image& i : L) { std::memcpy((uint8_t*)st.mapped + o, i.rgba.data(), i.rgba.size()); o += i.rgba.size(); }
    submitNow([&](VkCommandBuffer c) {
        auto barrier = [&](uint32_t mip, uint32_t cnt, VkImageLayout a, VkImageLayout b, VkAccessFlags sa, VkAccessFlags da, VkPipelineStageFlags ss, VkPipelineStageFlags ds) {
            VkImageMemoryBarrier m{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
            m.srcAccessMask = sa; m.dstAccessMask = da; m.oldLayout = a; m.newLayout = b;
            m.srcQueueFamilyIndex = m.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
            m.image = out.image;
            m.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, mip, cnt, 0, n};
            vkCmdPipelineBarrier(c, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &m);
        };
        const auto T = VK_PIPELINE_STAGE_TRANSFER_BIT;
        barrier(0, levels, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, T);
        VkBufferImageCopy r{};
        r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, n};
        r.imageExtent = ci.extent;
        vkCmdCopyBufferToImage(c, st.buffer, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &r);
        for (uint32_t m = 1; m < levels; ++m) {
            barrier(m - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_TRANSFER_READ_BIT, T, T);
            VkImageBlit b{};
            b.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m - 1, 0, n};
            b.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, m, 0, n};
            b.srcOffsets[1] = {(int)std::max(1u, w >> (m - 1)), (int)std::max(1u, h >> (m - 1)), 1};
            b.dstOffsets[1] = {(int)std::max(1u, w >> m), (int)std::max(1u, h >> m), 1};
            vkCmdBlitImage(c, out.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &b, VK_FILTER_LINEAR);
        }
        const auto R = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        if (levels > 1) barrier(0, levels - 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, R, VK_ACCESS_TRANSFER_READ_BIT, VK_ACCESS_SHADER_READ_BIT, T, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        barrier(levels - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, R, VK_ACCESS_TRANSFER_WRITE_BIT, VK_ACCESS_SHADER_READ_BIT, T, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    });
    ctx_->destroyBuffer(st);
    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = out.image;
    vi.viewType = depth ? VK_IMAGE_VIEW_TYPE_3D : (array ? VK_IMAGE_VIEW_TYPE_2D_ARRAY : VK_IMAGE_VIEW_TYPE_2D);
    vi.format = f;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, levels, 0, n};
    VKT(vkCreateImageView(ctx_->device, &vi, nullptr, &out.view));
    return true;
}

bool Renderer::init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& images) {
    ctx_ = ctx;
    format_ = colorFormat;
    extent_ = extent;
    VkDevice dev = ctx->device;
    VkPhysicalDeviceProperties props;
    vkGetPhysicalDeviceProperties(ctx->physical, &props);
    if (!(props.limits.framebufferColorSampleCounts & props.limits.framebufferDepthSampleCounts & VK_SAMPLE_COUNT_4_BIT)) return false;

    VkAttachmentDescription at[3]{};
    at[0].format = colorFormat;
    at[0].samples = samples_;
    at[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    at[0].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    at[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    at[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    at[1] = at[0];
    at[1].format = kDepth;
    at[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    at[2] = at[0];
    at[2].samples = VK_SAMPLE_COUNT_1_BIT;
    at[2].loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    at[2].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    VkAttachmentReference cr{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL}, dr{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL}, rr{2, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &cr;
    sub.pResolveAttachments = &rr;
    sub.pDepthStencilAttachment = &dr;
    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT | VK_PIPELINE_STAGE_LATE_FRAGMENT_TESTS_BIT;
    dep.dstStageMask = dep.srcStageMask;
    dep.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    dep.dstAccessMask = dep.srcAccessMask | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_READ_BIT;
    const uint32_t mask = 3;
    VkRenderPassMultiviewCreateInfo mv{VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO};
    mv.subpassCount = 1;
    mv.pViewMasks = &mask;
    mv.correlationMaskCount = 1;
    mv.pCorrelationMasks = &mask;
    VkRenderPassCreateInfo rp{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, &mv};
    rp.attachmentCount = 3;
    rp.pAttachments = at;
    rp.subpassCount = 1;
    rp.pSubpasses = &sub;
    rp.dependencyCount = 1;
    rp.pDependencies = &dep;
    VKT(vkCreateRenderPass(dev, &rp, nullptr, &pass_));

    if (!attachment(colorFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, VK_IMAGE_ASPECT_COLOR_BIT, msColor_)) return false;
    if (!attachment(kDepth, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, VK_IMAGE_ASPECT_DEPTH_BIT, depth_)) return false;
    for (VkImage img : images) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = img;
        vi.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        vi.format = colorFormat;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 2};
        VkImageView v;
        VKT(vkCreateImageView(dev, &vi, nullptr, &v));
        views_.push_back(v);
        VkImageView a[3] = {msColor_.view, depth_.view, v};
        VkFramebufferCreateInfo fi{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fi.renderPass = pass_;
        fi.attachmentCount = 3;
        fi.pAttachments = a;
        fi.width = extent.width;
        fi.height = extent.height;
        fi.layers = 1;
        VkFramebuffer fb;
        VKT(vkCreateFramebuffer(dev, &fi, nullptr, &fb));
        fbs_.push_back(fb);
    }

    const uint32_t align = std::max<uint32_t>(16, (uint32_t)props.limits.minUniformBufferOffsetAlignment);
    jointStride_ = ((uint32_t)sizeof(glm::mat4) * kMaxJoints + align - 1) / align * align;
    if (!ctx->createHostBuffer(sizeof(Ubo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, ubo_) || !ctx->createHostBuffer((VkDeviceSize)jointStride_ * kMaxChars, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, joints_) ||
        !ctx->createHostBuffer(sizeof(Vertex) * kDynVerts, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, dynVb_) || !ctx->createHostBuffer(4 * kDynIndices, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, dynIb_)) return false;

    VkSamplerCreateInfo sc{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sc.magFilter = sc.minFilter = VK_FILTER_LINEAR;
    sc.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sc.maxLod = 16;
    VKT(vkCreateSampler(dev, &sc, nullptr, &repeat_));
    sc.addressModeU = sc.addressModeV = sc.addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE;
    VKT(vkCreateSampler(dev, &sc, nullptr, &clamp_));

    const auto FS = VK_SHADER_STAGE_FRAGMENT_BIT;
    const auto CI = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    const VkDescriptorSetLayoutBinding b0[10] = {{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | FS, nullptr}, {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr},
        {2, CI, 1, FS, nullptr}, {3, CI, 1, FS, nullptr}, {4, CI, 1, FS, nullptr}, {5, CI, 1, FS, nullptr}, {6, CI, 1, FS, nullptr}, {7, CI, 1, FS, nullptr}, {8, CI, 1, FS, nullptr}, {9, CI, 1, FS, nullptr}};
    const VkDescriptorSetLayoutBinding b1{0, CI, 3, FS, nullptr};
    VkDescriptorSetLayoutCreateInfo sl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    sl.bindingCount = 10;
    sl.pBindings = b0;
    VKT(vkCreateDescriptorSetLayout(dev, &sl, nullptr, &set0_));
    sl.bindingCount = 1;
    sl.pBindings = &b1;
    VKT(vkCreateDescriptorSetLayout(dev, &sl, nullptr, &set1_));
    const VkDescriptorPoolSize ps[3] = {{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 24}, {VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC, 24}, {CI, 24 * 8 + 3 * MODEL_COUNT * kSkinsPerModel}};
    VkDescriptorPoolCreateInfo pi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    pi.maxSets = 24 + MODEL_COUNT * kSkinsPerModel;
    pi.poolSizeCount = 3;
    pi.pPoolSizes = ps;
    VKT(vkCreateDescriptorPool(dev, &pi, nullptr, &pool_));
    const VkDescriptorSetLayout sets[2] = {set0_, set1_};
    const VkPushConstantRange pc{VK_SHADER_STAGE_VERTEX_BIT | FS, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pl{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pl.setLayoutCount = 2;
    pl.pSetLayouts = sets;
    pl.pushConstantRangeCount = 1;
    pl.pPushConstantRanges = &pc;
    VKT(vkCreatePipelineLayout(dev, &pl, nullptr, &layout_));
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cp.queueFamilyIndex = ctx->queueFamily;
    VKT(vkCreateCommandPool(dev, &cp, nullptr, &cmdPool_));
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ca.commandPool = cmdPool_;
    ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ca.commandBufferCount = 1;
    VKT(vkAllocateCommandBuffers(dev, &ca, &cmd_));
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VKT(vkCreateFence(dev, &fi, nullptr, &fence_));
    return pipelines();
}

VkPipeline Renderer::pipeline(VkShaderModule vs, VkShaderModule fs, bool skin, bool blend, bool mirror) {
    const int32_t one = mirror ? 1 : 0;
    const VkSpecializationMapEntry me{0, 0, 4};
    const VkSpecializationInfo si{1, &me, 4, &one};
    const VkPipelineShaderStageCreateInfo st[2] = {{VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", &si},
                                                   {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", &si}};
    const VkVertexInputBindingDescription vb{0, skin ? 52u : 32u, VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription wa[5] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R8G8B8A8_SNORM, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 16}, {3, 0, VK_FORMAT_R8G8B8A8_UNORM, 24}, {4, 0, VK_FORMAT_R8G8B8A8_UINT, 28}};
    const VkVertexInputAttributeDescription sa[5] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0}, {1, 0, VK_FORMAT_R32G32B32_SFLOAT, 12}, {2, 0, VK_FORMAT_R32G32_SFLOAT, 24}, {3, 0, VK_FORMAT_R8G8B8A8_UINT, 32}, {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, 36}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 5;
    vi.pVertexAttributeDescriptions = skin ? sa : wa;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.cullMode = blend ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT;
    rs.frontFace = mirror ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE;
    rs.lineWidth = 1;
    if (blend) { rs.depthBiasEnable = VK_TRUE; rs.depthBiasConstantFactor = -2; rs.depthBiasSlopeFactor = -1.5f; }   // decals lie on their surface
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = samples_;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = !blend;
    ds.depthCompareOp = VK_COMPARE_OP_LESS_OR_EQUAL;
    VkPipelineColorBlendAttachmentState ba{};
    ba.colorWriteMask = 15;
    if (blend) {
        ba.blendEnable = VK_TRUE;
        ba.srcColorBlendFactor = ba.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        ba.dstColorBlendFactor = ba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1;
    cb.pAttachments = &ba;
    const VkDynamicState dy[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo di{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    di.dynamicStateCount = 2;
    di.pDynamicStates = dy;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.stageCount = 2;
    gp.pStages = st;
    gp.pVertexInputState = &vi;
    gp.pInputAssemblyState = &ia;
    gp.pViewportState = &vp;
    gp.pRasterizationState = &rs;
    gp.pMultisampleState = &ms;
    gp.pDepthStencilState = &ds;
    gp.pColorBlendState = &cb;
    gp.pDynamicState = &di;
    gp.layout = layout_;
    gp.renderPass = pass_;
    VkPipeline p = VK_NULL_HANDLE;
    const VkResult r = vkCreateGraphicsPipelines(ctx_->device, VK_NULL_HANDLE, 1, &gp, nullptr, &p);
    if (r != VK_SUCCESS) LOGE("Pipeline creation failed (%d)", (int)r);
    return p;
}

bool Renderer::pipelines() {
    VkShaderModule wv = shader(world_vert_spv, world_vert_spv_size), wf = shader(world_frag_spv, world_frag_spv_size), bf = shader(blend_frag_spv, blend_frag_spv_size),
                   sv = shader(skin_vert_spv, skin_vert_spv_size), sf = shader(skin_frag_spv, skin_frag_spv_size);
    bool ok = true;
    for (int m = 0; m < 2; ++m) {
        pipes_[m] = {pipeline(wv, wf, false, false, m), pipeline(wv, bf, false, true, m), pipeline(sv, sf, true, false, m)};
        ok &= pipes_[m].world && pipes_[m].blend && pipes_[m].skin;
    }
    for (VkShaderModule s : {wv, wf, bf, sv, sf}) vkDestroyShaderModule(ctx_->device, s, nullptr);
    return ok;
}

bool Renderer::loadAssets() {
    std::vector<std::string> names;
    char nm[40];
    for (int i = 0; i < M_COUNT; ++i) { std::snprintf(nm, sizeof nm, "tex/mat_%02d.jpg", i); names.push_back(nm); }
    for (int i = 0; i < M_COUNT; ++i) { std::snprintf(nm, sizeof nm, "tex/nrm_%02d.jpg", i); names.push_back(nm); }
    for (int i = 0; i < D_COUNT; ++i) { std::snprintf(nm, sizeof nm, "tex/dec_%02d.png", i); names.push_back(nm); }
    constexpr int kGlobes = 5;   // four worlds and the sky; their slopes, and the clouds
    for (const char* f : {"tex/pl_%d.jpg", "tex/pd_%d.jpg"}) for (int i = 0; i < kGlobes; ++i) { std::snprintf(nm, sizeof nm, f, i); names.push_back(nm); }
    names.push_back("tex/font.png");
    const size_t charBase = names.size();
    for (int m = 0; m < MODEL_COUNT; ++m) {
        for (int s = 0; s < kSkinsPerModel; ++s) names.push_back(std::string("tex/") + kModelNames[m] + "_" + kSkinNames[m][s] + ".jpg");
        names.push_back(std::string("tex/") + kModelNames[m] + "_normal.jpg");
        names.push_back(std::string("tex/") + kModelNames[m] + "_glow.jpg");
        for (int s = 0; s < kSkinsPerModel; ++s) names.push_back(std::string("tex/") + kModelNames[m] + "_" + kSkinNames[m][s] + "_glow.jpg");   // some skins have lights of their own
    }
    std::vector<Image> im(names.size());
    std::atomic<size_t> next{0};
    std::vector<std::thread> th;
    for (int t = 0; t < 4; ++t)
        th.emplace_back([&] {
            for (size_t i; (i = next++) < names.size();)
                if (const Asset a = findAsset(names[i])) decodeImage(a.data, a.size, im[i]);
        });
    for (std::thread& t : th) t.join();
    for (size_t i = 0; i < charBase; ++i)
        if (!im[i].w) { LOGE("Missing texture %s", names[i].c_str()); return false; }
    auto part = [&](size_t a, size_t n) { return std::vector<Image>(std::make_move_iterator(im.begin() + a), std::make_move_iterator(im.begin() + a + n)); };
    const auto S = VK_FORMAT_R8G8B8A8_SRGB, U = VK_FORMAT_R8G8B8A8_UNORM;
    if (!texture(part(0, M_COUNT), S, true, true, matCol_) || !texture(part(M_COUNT, M_COUNT), U, true, true, matNrm_) || !texture(part(2 * M_COUNT, D_COUNT), S, true, true, decals_) ||
        !texture(part(2 * M_COUNT + D_COUNT, kGlobes), S, true, true, globe_) || !texture(part(2 * M_COUNT + D_COUNT + kGlobes, kGlobes), U, true, true, globeD_) ||
        !texture(part(charBase - 1, 1), U, true, false, font_)) return false;
    Image flat, black;
    flat.w = flat.h = black.w = black.h = 1;
    flat.rgba = {128, 128, 255, 255};
    black.rgba = {0, 0, 0, 255};
    for (int m = 0; m < MODEL_COUNT; ++m) {
        const Asset a = findAsset(std::string("models/") + kModelNames[m] + ".omdl");
        SkinModel sm;
        if (!a || !loadSkinModel(a.data, a.size, sm) || sm.bones.size() > kMaxJoints) { LOGE("Bad model %s", kModelNames[m]); return false; }
        Model& g = models_[m];
        if (!ctx_->createHostBuffer(sm.v.size() * 52, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, g.vb) || !ctx_->createHostBuffer(sm.idx.size() * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, g.ib)) return false;
        std::memcpy(g.vb.mapped, sm.v.data(), sm.v.size() * 52);
        std::memcpy(g.ib.mapped, sm.idx.data(), sm.idx.size() * 4);
        g.indices = (uint32_t)sm.idx.size();
        const size_t src = charBase + (size_t)m * (2 * kSkinsPerModel + 2);
        size_t at[2 * kSkinsPerModel + 2] = {};   // where each picture went; a skin that does not exist looks like the first
        for (int s = 0; s < 2 * kSkinsPerModel + 2; ++s) {
            Image& i = im[src + s];
            const bool nrm = s == kSkinsPerModel;
            if (!i.w) {
                if (s < 3) return false;
                if (s < kSkinsPerModel) { at[s] = at[0]; continue; }
                if (s > kSkinsPerModel + 1) { at[s] = at[kSkinsPerModel + 1]; continue; }
                i = nrm ? flat : black;
            }
            Tex t;
            if (!texture({std::move(i)}, nrm ? U : S, true, false, t)) return false;
            at[s] = charTex_.size();
            charTex_.push_back(t);
        }
        for (int s = 0; s < kSkinsPerModel; ++s) {
            VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
            ai.descriptorPool = pool_;
            ai.descriptorSetCount = 1;
            ai.pSetLayouts = &set1_;
            VKT(vkAllocateDescriptorSets(ctx_->device, &ai, &g.sets[s]));
            const auto L = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
            const VkDescriptorImageInfo ii[3] = {{repeat_, charTex_[at[s]].view, L}, {repeat_, charTex_[at[kSkinsPerModel]].view, L}, {repeat_, charTex_[at[kSkinsPerModel + 2 + s]].view, L}};
            VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
            w.dstSet = g.sets[s];
            w.descriptorCount = 3;
            w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            w.pImageInfo = ii;
            vkUpdateDescriptorSets(ctx_->device, 1, &w, 0, nullptr);
        }
    }
    return true;
}

bool Renderer::setZones(const std::vector<ZoneMesh>& zones) {
    for (const ZoneMesh& z : zones) {
        Zone g;
        if (z.mesh.v.empty()) return false;
        if (!ctx_->createHostBuffer(z.mesh.v.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, g.vb) ||
            !ctx_->createHostBuffer((z.mesh.solid.size() + z.mesh.blend.size() + 1) * 4, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, g.ib)) return false;
        std::memcpy(g.vb.mapped, z.mesh.v.data(), z.mesh.v.size() * sizeof(Vertex));
        std::memcpy(g.ib.mapped, z.mesh.solid.data(), z.mesh.solid.size() * 4);
        std::memcpy((uint32_t*)g.ib.mapped + z.mesh.solid.size(), z.mesh.blend.data(), z.mesh.blend.size() * 4);
        g.blendBase = (uint32_t)z.mesh.solid.size();
        g.chunks = z.chunks;
        // lighting volume (or flat grey light when a map has not been baked)
        LightVolume flat;
        const LightVolume* lv = z.light;
        if (!lv || lv->col.empty()) {
            flat.n = {2, 2, 2};
            flat.origin = vec3(-500);
            flat.step = 1000;
            for (int i = 0; i < 8; ++i) { for (uint8_t v : {110, 110, 115, 120}) flat.col.push_back(v); for (uint8_t v : {150, 240, 140, 255}) flat.dir.push_back(v); }
            lv = &flat;
        }
        Image c, d;
        c.w = d.w = lv->n.x;
        c.h = d.h = lv->n.y;
        c.rgba = lv->col;
        d.rgba = lv->dir;
        if (!texture({c}, VK_FORMAT_R8G8B8A8_UNORM, false, false, g.col, lv->n.z) || !texture({d}, VK_FORMAT_R8G8B8A8_UNORM, false, false, g.dir, lv->n.z)) return false;
        g.volMin = lv->origin - vec3(lv->step * 0.5f);
        g.volInv = 1.0f / (vec3(lv->n) * lv->step);
        VkDescriptorSetAllocateInfo ai{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        ai.descriptorPool = pool_;
        ai.descriptorSetCount = 1;
        ai.pSetLayouts = &set0_;
        VKT(vkAllocateDescriptorSets(ctx_->device, &ai, &g.set));
        const auto L = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
        const VkDescriptorBufferInfo bi[2] = {{ubo_.buffer, 0, sizeof(Ubo)}, {joints_.buffer, 0, sizeof(glm::mat4) * kMaxJoints}};
        const VkDescriptorImageInfo ii[8] = {{repeat_, matCol_.view, L}, {repeat_, matNrm_.view, L}, {clamp_, decals_.view, L}, {clamp_, font_.view, L}, {clamp_, g.col.view, L}, {clamp_, g.dir.view, L}, {repeat_, globe_.view, L}, {repeat_, globeD_.view, L}};
        VkWriteDescriptorSet w[10]{};
        for (uint32_t i = 0; i < 10; ++i) {
            w[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
            w[i].dstSet = g.set;
            w[i].dstBinding = i;
            w[i].descriptorCount = 1;
            w[i].descriptorType = i == 0 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER : i == 1 ? VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER_DYNAMIC : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
            if (i < 2) w[i].pBufferInfo = &bi[i]; else w[i].pImageInfo = &ii[i - 2];
        }
        vkUpdateDescriptorSets(ctx_->device, 10, w, 0, nullptr);
        zones_.push_back(std::move(g));
    }
    return true;
}

void Renderer::drawScene(const SceneFrame& s, bool mirror) {
    const Zone& z = zones_[s.zone];
    const Pipes& p = pipes_[mirror ? 1 : 0];
    const VkDeviceSize zero = 0;
    const uint32_t noOff = 0;
    const auto G = VK_PIPELINE_BIND_POINT_GRAPHICS;
    vec3 mn = s.mirror.normal;
    auto refl = [&](const vec3& q) { return q - 2.0f * glm::dot(q - s.mirror.center, mn) * mn; };
    // visible chunks, nearest first
    struct V { float d; const Chunk* c; };
    static thread_local std::vector<V> vis;
    vis.clear();
    for (const Chunk& c : z.chunks) {
        if (mirror) {
            if (c.roomA != s.mirror.room && c.roomB != s.mirror.room) continue;
        } else {
            auto seen = [&](int r) { return r < 0 || s.roomVisible.empty() || (r < (int)s.roomVisible.size() && s.roomVisible[r]); };
            if (!seen(c.roomA) && !(c.roomB >= 0 && seen(c.roomB))) continue;
            if (outside(s.viewProj, c.lo, c.hi)) continue;
        }
        const vec3 q = glm::clamp(s.eye[0], c.lo, c.hi) - s.eye[0];
        if (c.fine && glm::dot(q, q) > kFineDist * kFineDist) continue;
        vis.push_back({glm::dot(q, q), &c});
    }
    std::sort(vis.begin(), vis.end(), [](const V& a, const V& b) { return a.d < b.d; });
    stats_.chunks += (uint32_t)vis.size();
    auto draw = [&](uint32_t n, uint32_t first) { if (n) { vkCmdDrawIndexed(cmd_, n, 1, first, 0, 0); stats_.triangles += n / 3; ++stats_.draws; } };
    // characters first: they are usually in front
    vkCmdBindPipeline(cmd_, G, p.skin);
    for (size_t i = 0; i < s.chars.size() && i < kMaxChars; ++i) {
        const CharDraw& c = s.chars[i];
        if (mirror ? !c.inMirror : !c.inWorld) continue;
        if (!mirror && c.room >= 0 && !s.roomVisible.empty() && c.room < (int)s.roomVisible.size() && !s.roomVisible[c.room]) continue;
        if (mirror && glm::length(c.center - s.mirror.center) > 12.0f) continue;
        const vec3 ctr = mirror ? refl(c.center) : c.center;
        if (outside(s.viewProj, ctr - vec3(c.radius), ctr + vec3(c.radius))) continue;
        const uint32_t off = (uint32_t)i * jointStride_;
        const Model& m = models_[c.model];
        const VkDescriptorSet sets[2] = {z.set, m.sets[std::clamp(c.skin, 0, kSkinsPerModel - 1)]};
        vkCmdBindDescriptorSets(cmd_, G, layout_, 0, 2, sets, 1, &off);
        const Push pc{vec4(c.tint, c.glow), vec4(c.fuzz, c.blood, c.wet, c.scale), c.wound};
        vkCmdPushConstants(cmd_, layout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof pc, &pc);
        vkCmdBindVertexBuffers(cmd_, 0, 1, &m.vb.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, m.ib.buffer, 0, VK_INDEX_TYPE_UINT32);
        draw(m.indices, 0);
    }
    vkCmdBindPipeline(cmd_, G, p.world);
    vkCmdBindDescriptorSets(cmd_, G, layout_, 0, 1, &z.set, 1, &noOff);
    if (dynSolid_) {
        vkCmdBindVertexBuffers(cmd_, 0, 1, &dynVb_.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, dynIb_.buffer, 0, VK_INDEX_TYPE_UINT32);
        draw(dynSolid_, 0);
    }
    vkCmdBindVertexBuffers(cmd_, 0, 1, &z.vb.buffer, &zero);
    vkCmdBindIndexBuffer(cmd_, z.ib.buffer, 0, VK_INDEX_TYPE_UINT32);
    for (const V& v : vis) draw(v.c->solidCount, v.c->solidFirst);
    vkCmdBindPipeline(cmd_, G, p.blend);
    for (size_t i = vis.size(); i-- > 0;) draw(vis[i].c->blendCount, z.blendBase + vis[i].c->blendFirst);
    if (dynBlend_) {
        vkCmdBindVertexBuffers(cmd_, 0, 1, &dynVb_.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, dynIb_.buffer, 0, VK_INDEX_TYPE_UINT32);
        draw(dynBlend_, dynSolid_);
    }
}

void Renderer::render(uint32_t imageIndex, const SceneFrame& s) {
    VkDevice dev = ctx_->device;
    if (inFlight_) {
        vkWaitForFences(dev, 1, &fence_, VK_TRUE, UINT64_MAX);
        vkResetFences(dev, 1, &fence_);
        inFlight_ = false;
    }
    stats_ = {};
    const Zone& z = zones_[s.zone];
    Ubo u{};
    for (int e = 0; e < 2; ++e) { u.viewProj[e] = s.viewProj[e]; u.eye[e] = vec4(s.eye[e], 1); }
    u.fog = s.fog;
    u.misc = vec4(s.power, s.time, s.exposure, 1.0f / 160.0f);
    u.volMin = vec4(z.volMin, 0);
    u.volInv = vec4(z.volInv, 0);
    u.mirC = vec4(s.mirror.center, 0);
    u.mirR = vec4(s.mirror.right, s.mirror.halfW);
    u.mirU = vec4(s.mirror.up, s.mirror.halfH);
    u.mirN = vec4(s.mirror.normal, 0);
    for (int i = 0; i < kDynLights; ++i) {
        u.lightPos[i] = vec4(s.lights[i].pos, s.lights[i].radius);
        u.lightCol[i] = vec4(s.lights[i].color, s.lights[i].intensity);
        u.lightCone[i] = vec4(s.lights[i].dir, s.lights[i].cosHalf);
    }
    u.view = vec4(s.look, s.fear);
    u.mood = s.mood;
    u.dark = s.dark;
    std::memcpy(ubo_.mapped, &u, sizeof u);
    for (size_t i = 0; i < s.chars.size() && i < kMaxChars; ++i) std::memcpy((uint8_t*)joints_.mapped + i * jointStride_, s.chars[i].joints, sizeof(glm::mat4) * kMaxJoints);
    if (pendingValid_) {
        pendingValid_ = false;
        const MeshData& m = pending_;
        if (m.v.size() <= kDynVerts && m.solid.size() + m.blend.size() <= kDynIndices) {
            std::memcpy(dynVb_.mapped, m.v.data(), m.v.size() * sizeof(Vertex));
            std::memcpy(dynIb_.mapped, m.solid.data(), m.solid.size() * 4);
            std::memcpy((uint32_t*)dynIb_.mapped + m.solid.size(), m.blend.data(), m.blend.size() * 4);
            dynSolid_ = (uint32_t)m.solid.size();
            dynBlend_ = (uint32_t)m.blend.size();
        } else LOGW("Dynamic mesh too large: %zu vertices, %zu indices", m.v.size(), m.solid.size() + m.blend.size());
    }
    vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd_, &bi);
    VkClearValue cv[3]{};
    cv[0].color = {{0, 0, 0, 1}};
    cv[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rb.renderPass = pass_;
    rb.framebuffer = fbs_[imageIndex];
    rb.renderArea = {{0, 0}, extent_};
    rb.clearValueCount = 3;
    rb.pClearValues = cv;
    vkCmdBeginRenderPass(cmd_, &rb, VK_SUBPASS_CONTENTS_INLINE);
    const VkViewport vp{0, 0, (float)extent_.width, (float)extent_.height, 0, 1};
    const VkRect2D sc{{0, 0}, extent_};
    vkCmdSetViewport(cmd_, 0, 1, &vp);
    vkCmdSetScissor(cmd_, 0, 1, &sc);
    if (s.mirror.enabled) drawScene(s, true);
    drawScene(s, false);
    vkCmdEndRenderPass(cmd_);
    vkEndCommandBuffer(cmd_);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd_;
    if (vkQueueSubmit(ctx_->queue, 1, &si, fence_) == VK_SUCCESS) inFlight_ = true;
}

void Renderer::shutdown() {
    if (!ctx_ || !ctx_->device) return;
    VkDevice dev = ctx_->device;
    vkDeviceWaitIdle(dev);
    for (Zone& z : zones_) { ctx_->destroyBuffer(z.vb); ctx_->destroyBuffer(z.ib); free(z.col); free(z.dir); }
    zones_.clear();
    for (Model& m : models_) { ctx_->destroyBuffer(m.vb); ctx_->destroyBuffer(m.ib); }
    for (Tex& t : charTex_) free(t);
    charTex_.clear();
    for (Tex* t : {&matCol_, &matNrm_, &globe_, &globeD_, &decals_, &font_, &msColor_, &depth_}) free(*t);
    for (VkContext::Buffer* b : {&ubo_, &joints_, &dynVb_, &dynIb_}) ctx_->destroyBuffer(*b);
    for (VkFramebuffer f : fbs_) vkDestroyFramebuffer(dev, f, nullptr);
    for (VkImageView v : views_) vkDestroyImageView(dev, v, nullptr);
    fbs_.clear();
    views_.clear();
    for (Pipes& p : pipes_) for (VkPipeline q : {p.world, p.blend, p.skin}) if (q) vkDestroyPipeline(dev, q, nullptr);
    if (layout_) vkDestroyPipelineLayout(dev, layout_, nullptr);
    if (set0_) vkDestroyDescriptorSetLayout(dev, set0_, nullptr);
    if (set1_) vkDestroyDescriptorSetLayout(dev, set1_, nullptr);
    if (pool_) vkDestroyDescriptorPool(dev, pool_, nullptr);
    if (repeat_) vkDestroySampler(dev, repeat_, nullptr);
    if (clamp_) vkDestroySampler(dev, clamp_, nullptr);
    if (fence_) vkDestroyFence(dev, fence_, nullptr);
    if (cmdPool_) vkDestroyCommandPool(dev, cmdPool_, nullptr);
    if (pass_) vkDestroyRenderPass(dev, pass_, nullptr);
    ctx_ = nullptr;
}

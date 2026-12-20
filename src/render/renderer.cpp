#include "renderer.h"

#include <cmath>
#include <cstring>

#include "common/log.h"
#include "level_frag_spv.h"
#include "level_vert_spv.h"
#include "mirror_frag_spv.h"
#include "beam_frag_spv.h"
#include "scene_frag_spv.h"
#include "scene_vert_spv.h"
#include "skin_frag_spv.h"
#include "skin_vert_spv.h"

#include <algorithm>

namespace {
struct FrameUbo {
    glm::mat4 viewProj[2];
    glm::vec4 lightDir;
    glm::vec4 eyePos[2];
    glm::vec4 mirrorCenter;
    glm::vec4 mirrorRight;   // xyz = right, w = half width
    glm::vec4 mirrorUp;      // xyz = up, w = half height
    glm::vec4 mirrorNormal;
    glm::vec4 lightPos[kMaxLights];
    glm::vec4 lightCol[kMaxLights];
    glm::vec4 lightCone[kMaxLights];
};
struct Push {
    glm::mat4 model;
    glm::vec4 color;
    glm::vec4 params;
};
static_assert(sizeof(Push) == 96, "push constant size");
constexpr VkFormat kDepthFormat = VK_FORMAT_D32_SFLOAT;
constexpr uint32_t kViewMask = 0b11;  // render to array layers 0 and 1 (left, right eye)
}  // namespace

VkShaderModule Renderer::makeShader(const uint8_t* code, size_t size) {
    VkShaderModuleCreateInfo ci{VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO};
    ci.codeSize = size;
    ci.pCode = reinterpret_cast<const uint32_t*>(code);
    VkShaderModule m = VK_NULL_HANDLE;
    vkCreateShaderModule(ctx_->device, &ci, nullptr, &m);
    return m;
}

VkPipeline Renderer::makePipeline(VkShaderModule vs, VkShaderModule fs, const VkPipelineVertexInputStateCreateInfo& vi, VkPipelineLayout layout,
                                  VkCullModeFlags cull, bool additive) {
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", nullptr};
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = cull;
    rs.frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE;  // XR projection already y-flips for Vulkan
    rs.lineWidth = 1.0f;
    VkPipelineMultisampleStateCreateInfo ms{VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO};
    ms.rasterizationSamples = VK_SAMPLE_COUNT_1_BIT;
    VkPipelineDepthStencilStateCreateInfo ds{VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO};
    ds.depthTestEnable = VK_TRUE;
    ds.depthWriteEnable = VK_TRUE;
    ds.depthCompareOp = VK_COMPARE_OP_LESS;
    VkPipelineColorBlendAttachmentState cba{};
    cba.colorWriteMask = 0xF;
    if (additive) {  // light adds to what is behind it and never hides anything
        cba.blendEnable = VK_TRUE;
        cba.srcColorBlendFactor = cba.dstColorBlendFactor = cba.srcAlphaBlendFactor = cba.dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        cba.colorBlendOp = cba.alphaBlendOp = VK_BLEND_OP_ADD;
        ds.depthWriteEnable = VK_FALSE;
    }
    VkPipelineColorBlendStateCreateInfo cb{VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO};
    cb.attachmentCount = 1;
    cb.pAttachments = &cba;
    VkDynamicState dyn[2] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dsi{VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO};
    dsi.dynamicStateCount = 2;
    dsi.pDynamicStates = dyn;
    VkGraphicsPipelineCreateInfo gp{VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO};
    gp.stageCount = 2;
    gp.pStages = stages;
    gp.pVertexInputState = &vi;
    gp.pInputAssemblyState = &ia;
    gp.pViewportState = &vp;
    gp.pRasterizationState = &rs;
    gp.pMultisampleState = &ms;
    gp.pDepthStencilState = &ds;
    gp.pColorBlendState = &cb;
    gp.pDynamicState = &dsi;
    gp.layout = layout;
    gp.renderPass = renderPass_;
    VkPipeline pipeline = VK_NULL_HANDLE;
    VkResult pr = vkCreateGraphicsPipelines(ctx_->device, VK_NULL_HANDLE, 1, &gp, nullptr, &pipeline);
    if (pr != VK_SUCCESS) {
        LOGE("Pipeline creation failed (%d)", (int)pr);
        return VK_NULL_HANDLE;
    }
    return pipeline;
}

bool Renderer::createMeshes() {
    std::vector<Vertex> verts;
    std::vector<uint16_t> idx;

    // --- sphere (unit radius), CCW outward ---
    {
        Mesh& m = meshes_[MESH_SPHERE];
        m.firstIndex = (uint32_t)idx.size();
        m.vertexOffset = (int32_t)verts.size();
        const int stacks = 14, slices = 24;
        const float pi = 3.14159265358979f;
        for (int i = 0; i <= stacks; ++i) {
            float th = pi * i / stacks;
            for (int j = 0; j <= slices; ++j) {
                float ph = 2 * pi * j / slices;
                glm::vec3 p(std::sin(th) * std::cos(ph), std::cos(th), std::sin(th) * std::sin(ph));
                verts.push_back({p, p});
            }
        }
        for (int i = 0; i < stacks; ++i)
            for (int j = 0; j < slices; ++j) {
                uint16_t a = (uint16_t)(i * (slices + 1) + j), b = (uint16_t)(a + slices + 1);
                idx.insert(idx.end(), {a, (uint16_t)(a + 1), b, (uint16_t)(a + 1), (uint16_t)(b + 1), b});
            }
        m.indexCount = (uint32_t)idx.size() - m.firstIndex;
    }
    // --- cube (unit edge, centred) ---
    {
        Mesh& m = meshes_[MESH_CUBE];
        m.firstIndex = (uint32_t)idx.size();
        m.vertexOffset = (int32_t)verts.size();
        struct Face { glm::vec3 n, u, v; };  // u x v == n gives CCW from outside
        const Face faces[6] = {
            {{1, 0, 0}, {0, 1, 0}, {0, 0, 1}},  {{-1, 0, 0}, {0, 0, 1}, {0, 1, 0}},
            {{0, 1, 0}, {0, 0, 1}, {1, 0, 0}},  {{0, -1, 0}, {1, 0, 0}, {0, 0, 1}},
            {{0, 0, 1}, {1, 0, 0}, {0, 1, 0}},  {{0, 0, -1}, {0, 1, 0}, {1, 0, 0}},
        };
        for (auto& f : faces) {
            uint16_t base = (uint16_t)(verts.size() - m.vertexOffset);
            verts.push_back({f.n * 0.5f - f.u * 0.5f - f.v * 0.5f, f.n});
            verts.push_back({f.n * 0.5f + f.u * 0.5f - f.v * 0.5f, f.n});
            verts.push_back({f.n * 0.5f + f.u * 0.5f + f.v * 0.5f, f.n});
            verts.push_back({f.n * 0.5f - f.u * 0.5f + f.v * 0.5f, f.n});
            idx.insert(idx.end(), {base, (uint16_t)(base + 1), (uint16_t)(base + 2), base, (uint16_t)(base + 2), (uint16_t)(base + 3)});
        }
        m.indexCount = (uint32_t)idx.size() - m.firstIndex;
    }
    // --- quad in the XZ plane, normal +Y ---
    {
        Mesh& m = meshes_[MESH_QUAD];
        m.firstIndex = (uint32_t)idx.size();
        m.vertexOffset = (int32_t)verts.size();
        glm::vec3 n(0, 1, 0);
        verts.push_back({{-0.5f, 0, -0.5f}, n});
        verts.push_back({{-0.5f, 0, 0.5f}, n});
        verts.push_back({{0.5f, 0, 0.5f}, n});
        verts.push_back({{0.5f, 0, -0.5f}, n});
        idx.insert(idx.end(), {0, 1, 2, 0, 2, 3});
        m.indexCount = 6;
    }

    if (!ctx_->createHostBuffer(verts.size() * sizeof(Vertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, vertexBuf_)) return false;
    if (!ctx_->createHostBuffer(idx.size() * sizeof(uint16_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, indexBuf_)) return false;
    std::memcpy(vertexBuf_.mapped, verts.data(), verts.size() * sizeof(Vertex));
    std::memcpy(indexBuf_.mapped, idx.data(), idx.size() * sizeof(uint16_t));
    return true;
}

bool Renderer::init(VkContext* ctx, VkFormat colorFormat, VkExtent2D extent, const std::vector<VkImage>& arrayImages) {
    ctx_ = ctx;
    format_ = colorFormat;
    extent_ = extent;
    VkDevice dev = ctx_->device;

    // ---- render pass with multiview ----
    VkAttachmentDescription att[2]{};
    att[0].format = colorFormat;
    att[0].samples = VK_SAMPLE_COUNT_1_BIT;
    att[0].loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR;
    att[0].storeOp = VK_ATTACHMENT_STORE_OP_STORE;
    att[0].stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE;
    att[0].stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[0].initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    att[0].finalLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;  // what the XR runtime expects
    att[1] = att[0];
    att[1].format = kDepthFormat;
    att[1].storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE;
    att[1].finalLayout = VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL;
    VkAttachmentReference colorRef{0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkAttachmentReference depthRef{1, VK_IMAGE_LAYOUT_DEPTH_STENCIL_ATTACHMENT_OPTIMAL};
    VkSubpassDescription sub{};
    sub.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS;
    sub.colorAttachmentCount = 1;
    sub.pColorAttachments = &colorRef;
    sub.pDepthStencilAttachment = &depthRef;
    VkSubpassDependency dep{};
    dep.srcSubpass = VK_SUBPASS_EXTERNAL;
    dep.dstSubpass = 0;
    dep.srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT | VK_PIPELINE_STAGE_EARLY_FRAGMENT_TESTS_BIT;
    dep.dstStageMask = dep.srcStageMask;
    dep.dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT | VK_ACCESS_DEPTH_STENCIL_ATTACHMENT_WRITE_BIT;
    uint32_t viewMask = kViewMask, corrMask = kViewMask;
    VkRenderPassMultiviewCreateInfo mv{VK_STRUCTURE_TYPE_RENDER_PASS_MULTIVIEW_CREATE_INFO};
    mv.subpassCount = 1;
    mv.pViewMasks = &viewMask;
    mv.correlationMaskCount = 1;
    mv.pCorrelationMasks = &corrMask;
    VkRenderPassCreateInfo rpci{VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO, &mv};
    rpci.attachmentCount = 2;
    rpci.pAttachments = att;
    rpci.subpassCount = 1;
    rpci.pSubpasses = &sub;
    rpci.dependencyCount = 1;
    rpci.pDependencies = &dep;
    if (vkCreateRenderPass(dev, &rpci, nullptr, &renderPass_) != VK_SUCCESS) return false;

    // ---- depth (2-layer array) ----
    VkImageCreateInfo dci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    dci.imageType = VK_IMAGE_TYPE_2D;
    dci.format = kDepthFormat;
    dci.extent = {extent.width, extent.height, 1};
    dci.mipLevels = 1;
    dci.arrayLayers = 2;
    dci.samples = VK_SAMPLE_COUNT_1_BIT;
    dci.tiling = VK_IMAGE_TILING_OPTIMAL;
    dci.usage = VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT;
    dci.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(dev, &dci, nullptr, &depthImage_) != VK_SUCCESS) return false;
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, depthImage_, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = ctx_->findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mai.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(dev, &mai, nullptr, &depthMemory_) != VK_SUCCESS) return false;
    vkBindImageMemory(dev, depthImage_, depthMemory_, 0);
    VkImageViewCreateInfo dvi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    dvi.image = depthImage_;
    dvi.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
    dvi.format = kDepthFormat;
    dvi.subresourceRange = {VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, 0, 2};
    if (vkCreateImageView(dev, &dvi, nullptr, &depthView_) != VK_SUCCESS) return false;

    // ---- colour views + framebuffers (layers=1 with multiview; the view is a 2-layer array) ----
    for (VkImage img : arrayImages) {
        VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
        vi.image = img;
        vi.viewType = VK_IMAGE_VIEW_TYPE_2D_ARRAY;
        vi.format = colorFormat;
        vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 2};
        VkImageView view;
        if (vkCreateImageView(dev, &vi, nullptr, &view) != VK_SUCCESS) return false;
        colorViews_.push_back(view);
        VkImageView atts[2] = {view, depthView_};
        VkFramebufferCreateInfo fci{VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO};
        fci.renderPass = renderPass_;
        fci.attachmentCount = 2;
        fci.pAttachments = atts;
        fci.width = extent.width;
        fci.height = extent.height;
        fci.layers = 1;
        VkFramebuffer fb;
        if (vkCreateFramebuffer(dev, &fci, nullptr, &fb) != VK_SUCCESS) return false;
        framebuffers_.push_back(fb);
    }

    // ---- descriptors / uniform buffers (set 0: per-frame data + skinning joint matrices) ----
    if (!ctx_->createHostBuffer(sizeof(FrameUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, uniformBuf_)) return false;
    if (!ctx_->createHostBuffer(sizeof(glm::mat4) * kMaxJoints, VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, jointBuf_)) return false;
    std::memset(jointBuf_.mapped, 0, sizeof(glm::mat4) * kMaxJoints);
    VkDescriptorSetLayoutBinding b[2] = {
        {0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr},
        {1, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT, nullptr}};
    VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dsl.bindingCount = 2;
    dsl.pBindings = b;
    vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &setLayout_);
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 2};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 1;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dpi, nullptr, &descPool_);
    VkDescriptorSetAllocateInfo dsa{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    dsa.descriptorPool = descPool_;
    dsa.descriptorSetCount = 1;
    dsa.pSetLayouts = &setLayout_;
    vkAllocateDescriptorSets(dev, &dsa, &descSet_);
    VkDescriptorBufferInfo dbi[2] = {{uniformBuf_.buffer, 0, sizeof(FrameUbo)}, {jointBuf_.buffer, 0, sizeof(glm::mat4) * kMaxJoints}};
    VkWriteDescriptorSet wr[2]{};
    for (int i = 0; i < 2; ++i) {
        wr[i].sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        wr[i].dstSet = descSet_;
        wr[i].dstBinding = (uint32_t)i;
        wr[i].descriptorCount = 1;
        wr[i].descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
        wr[i].pBufferInfo = &dbi[i];
    }
    vkUpdateDescriptorSets(dev, 2, wr, 0, nullptr);

    // ---- static-geometry pipeline ----
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pli.setLayoutCount = 1;
    pli.pSetLayouts = &setLayout_;
    pli.pushConstantRangeCount = 1;
    pli.pPushConstantRanges = &pcr;
    vkCreatePipelineLayout(dev, &pli, nullptr, &pipelineLayout_);

    VkShaderModule vs = makeShader(scene_vert_spv, scene_vert_spv_size);
    VkShaderModule fs = makeShader(scene_frag_spv, scene_frag_spv_size);
    VkVertexInputBindingDescription vb{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[2] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 2;
    vi.pVertexAttributeDescriptions = va;
    pipeline_ = makePipeline(vs, fs, vi, pipelineLayout_);
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    if (!pipeline_) return false;

    // ---- commands + sync ----
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT;
    cpi.queueFamilyIndex = ctx_->queueFamily;
    vkCreateCommandPool(dev, &cpi, nullptr, &cmdPool_);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = cmdPool_;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    vkAllocateCommandBuffers(dev, &cai, &cmd_);
    VkFenceCreateInfo fi{VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    vkCreateFence(dev, &fi, nullptr, &fence_);

    return createMeshes();
}

void Renderer::render(uint32_t imageIndex, const SceneFrame& scene) {
    VkDevice dev = ctx_->device;
    if (fenceInFlight_) {
        vkWaitForFences(dev, 1, &fence_, VK_TRUE, UINT64_MAX);
        vkResetFences(dev, 1, &fence_);
        fenceInFlight_ = false;
    }

    FrameUbo ubo{};
    ubo.viewProj[0] = scene.viewProj[0];
    ubo.viewProj[1] = scene.viewProj[1];
    ubo.lightDir = glm::vec4(scene.lightDir, scene.dark);
    ubo.eyePos[0] = glm::vec4(scene.eyePos[0], 1.0f);
    ubo.eyePos[1] = glm::vec4(scene.eyePos[1], 1.0f);
    ubo.mirrorCenter = glm::vec4(scene.mirror.center, 1.0f);
    ubo.mirrorRight = glm::vec4(scene.mirror.right, scene.mirror.halfW);
    ubo.mirrorUp = glm::vec4(scene.mirror.up, scene.mirror.halfH);
    ubo.mirrorNormal = glm::vec4(scene.mirror.normal, 0.0f);
    for (int i = 0; i < kMaxLights; ++i) {
        ubo.lightPos[i] = scene.lights[i].posRadius;
        ubo.lightCol[i] = scene.lights[i].colorIntensity;
        ubo.lightCone[i] = scene.lights[i].cone;
    }
    std::memcpy(uniformBuf_.mapped, &ubo, sizeof(ubo));
    if (pendingDynValid_ && decorReady_) {  // the GPU is idle here (fence waited), so the dynamic mesh can be rewritten
        writeDecorSlot(dynDecor_, pendingDyn_, nullptr);
        pendingDynValid_ = false;
    }
    if (decorReady_) {
        if (scene.mirror.enabled && !scene.hats.empty()) writeDecorSlot(hatDecor_, scene.hats, &scene.mirror);
        else hatDecor_.solidCount = hatDecor_.glowCount = 0;
    }

    vkResetCommandBuffer(cmd_, 0);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd_, &bi);

    VkClearValue clears[2];
    clears[0].color = {{scene.clear.r, scene.clear.g, scene.clear.b, scene.clear.a}};
    clears[1].depthStencil = {1.0f, 0};
    VkRenderPassBeginInfo rb{VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO};
    rb.renderPass = renderPass_;
    rb.framebuffer = framebuffers_[imageIndex];
    rb.renderArea = {{0, 0}, extent_};
    rb.clearValueCount = 2;
    rb.pClearValues = clears;
    vkCmdBeginRenderPass(cmd_, &rb, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline_);
    vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, pipelineLayout_, 0, 1, &descSet_, 0, nullptr);
    VkViewport vp{0, 0, (float)extent_.width, (float)extent_.height, 0.0f, 1.0f};
    VkRect2D sc{{0, 0}, extent_};
    vkCmdSetViewport(cmd_, 0, 1, &vp);
    vkCmdSetScissor(cmd_, 0, 1, &sc);
    VkDeviceSize off = 0;
    vkCmdBindVertexBuffers(cmd_, 0, 1, &vertexBuf_.buffer, &off);
    vkCmdBindIndexBuffer(cmd_, indexBuf_.buffer, 0, VK_INDEX_TYPE_UINT16);
    for (const DrawItem& d : scene.draws) {
        Push p{d.model, d.color, glm::vec4(d.grid ? 1.0f : 0.0f, 0, 0, 0)};
        vkCmdPushConstants(cmd_, pipelineLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
        const Mesh& m = meshes_[d.mesh];
        vkCmdDrawIndexed(cmd_, m.indexCount, 1, m.firstIndex, m.vertexOffset, 0);
    }
    if (scene.drawLevel && levelReady_) {
        vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, levelPipeline_);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
        VkDeviceSize zero = 0;
        vkCmdBindVertexBuffers(cmd_, 0, 1, &lvVertexBuf_.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, lvIndexBuf_.buffer, 0, VK_INDEX_TYPE_UINT32);
        for (const LevelPrim& prim : lvPrims_) {
            if (prim.object && !scene.objectVisible) continue;
            Push p{prim.object ? scene.objectModel : glm::mat4(1.0f), prim.color, glm::vec4(prim.emissive, 0.0f)};
            vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
            vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &levelSets_[prim.materialSet], 0, nullptr);
            vkCmdDrawIndexed(cmd_, prim.indexCount, 1, prim.firstIndex, 0, 0);
        }
    }
    if (scene.drawLevel && decorReady_) {
        vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, levelPipeline_);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &decorSet_, 0, nullptr);
        if (scene.zone >= 0 && scene.zone < (int)zoneDecor_.size()) drawDecorSlot(zoneDecor_[scene.zone]);
        drawDecorSlot(dynDecor_);
    }
    if (scene.avatar.visible && avatarReady_) {
        std::memcpy(jointBuf_.mapped, scene.avatar.joints.data(), sizeof(glm::mat4) * kMaxJoints);
        vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinPipeline_);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
        VkDeviceSize zero = 0;
        vkCmdBindVertexBuffers(cmd_, 0, 1, &avVertexBuf_.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, avIndexBuf_.buffer, 0, VK_INDEX_TYPE_UINT32);
        Push p{scene.avatar.model, glm::vec4(1.0f), glm::vec4(0.0f)};
        vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
        for (const AvatarPrim& prim : avPrims_) {
            if (prim.isHead && !scene.avatar.drawHead) continue;
            p.color = prim.isFur ? scene.avatar.fur : glm::vec4(1.0f);
            vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
            if (prim.materialSet >= 0) vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &avatarSets_[prim.materialSet], 0, nullptr);
            vkCmdDrawIndexed(cmd_, prim.indexCount, 1, prim.firstIndex, 0, 0);
        }
    }
    if (scene.mirror.enabled && decorReady_) {
        // The reflection: the avatar (head included, so you see your own face) and worn cosmetics, mirrored behind the glass.
        if (scene.avatar.visible && avatarReady_ && skinMirrorPipeline_) {
            const glm::vec3 n = scene.mirror.normal;
            const float d = glm::dot(n, scene.mirror.center);
            glm::mat4 refl(1.0f);  // p' = p - 2 (n.p - d) n
            for (int c = 0; c < 3; ++c)
                for (int r = 0; r < 3; ++r) refl[c][r] = (c == r ? 1.0f : 0.0f) - 2.0f * n[r] * n[c];
            refl[3] = glm::vec4(2.0f * d * n, 1.0f);
            vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinMirrorPipeline_);
            vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
            VkDeviceSize zero = 0;
            vkCmdBindVertexBuffers(cmd_, 0, 1, &avVertexBuf_.buffer, &zero);
            vkCmdBindIndexBuffer(cmd_, avIndexBuf_.buffer, 0, VK_INDEX_TYPE_UINT32);
            Push p{refl * scene.avatar.model, glm::vec4(1.0f), glm::vec4(0.0f)};
            vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
            for (const AvatarPrim& prim : avPrims_) {
                p.color = prim.isFur ? scene.avatar.fur : glm::vec4(1.0f);
                vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
                if (prim.materialSet >= 0) vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &avatarSets_[prim.materialSet], 0, nullptr);
                vkCmdDrawIndexed(cmd_, prim.indexCount, 1, prim.firstIndex, 0, 0);
            }
        }
        if ((hatDecor_.solidCount || hatDecor_.glowCount) && levelMirrorPipeline_) {
            vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, levelMirrorPipeline_);
            vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
            vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &decorSet_, 0, nullptr);
            drawDecorSlot(hatDecor_);
        }
    }
    if (scene.drawLevel && beamPipeline_ && beamDecor_.solidCount) {
        vkCmdBindPipeline(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, beamPipeline_);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 0, 1, &descSet_, 0, nullptr);
        vkCmdBindDescriptorSets(cmd_, VK_PIPELINE_BIND_POINT_GRAPHICS, skinLayout_, 1, 1, &decorSet_, 0, nullptr);
        VkDeviceSize zero = 0;
        vkCmdBindVertexBuffers(cmd_, 0, 1, &beamDecor_.vb.buffer, &zero);
        vkCmdBindIndexBuffer(cmd_, beamDecor_.ib.buffer, 0, VK_INDEX_TYPE_UINT32);
        Push p{glm::mat4(1.0f), scene.beamColor, glm::vec4(beamY_[0], beamY_[1], 0.0f, 0.0f)};
        vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
        vkCmdDrawIndexed(cmd_, beamDecor_.solidCount, 1, 0, 0, 0);
    }
    vkCmdEndRenderPass(cmd_);
    vkEndCommandBuffer(cmd_);

    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd_;
    vkQueueSubmit(ctx_->queue, 1, &si, fence_);
    fenceInFlight_ = true;
}

void Renderer::shutdown() {
    if (!ctx_ || !ctx_->device) return;
    VkDevice dev = ctx_->device;
    vkDeviceWaitIdle(dev);
    if (levelMirrorPipeline_) vkDestroyPipeline(dev, levelMirrorPipeline_, nullptr);
    if (beamPipeline_) vkDestroyPipeline(dev, beamPipeline_, nullptr);
    if (skinMirrorPipeline_) vkDestroyPipeline(dev, skinMirrorPipeline_, nullptr);
    if (decorPool_) vkDestroyDescriptorPool(dev, decorPool_, nullptr);
    if (decorPalette_.sampler) vkDestroySampler(dev, decorPalette_.sampler, nullptr);
    if (decorPalette_.view) vkDestroyImageView(dev, decorPalette_.view, nullptr);
    if (decorPalette_.image) vkDestroyImage(dev, decorPalette_.image, nullptr);
    if (decorPalette_.memory) vkFreeMemory(dev, decorPalette_.memory, nullptr);
    for (DecorSlot& sl : zoneDecor_) {
        ctx_->destroyBuffer(sl.vb);
        ctx_->destroyBuffer(sl.ib);
    }
    for (DecorSlot* sl : {&dynDecor_, &hatDecor_, &beamDecor_}) {
        ctx_->destroyBuffer(sl->vb);
        ctx_->destroyBuffer(sl->ib);
    }
    if (levelPipeline_) vkDestroyPipeline(dev, levelPipeline_, nullptr);
    if (levelPool_) vkDestroyDescriptorPool(dev, levelPool_, nullptr);
    for (auto& t : lvTextures_) {
        if (t.sampler) vkDestroySampler(dev, t.sampler, nullptr);
        if (t.view) vkDestroyImageView(dev, t.view, nullptr);
        if (t.image) vkDestroyImage(dev, t.image, nullptr);
        if (t.memory) vkFreeMemory(dev, t.memory, nullptr);
    }
    ctx_->destroyBuffer(lvVertexBuf_);
    ctx_->destroyBuffer(lvIndexBuf_);
    if (skinPipeline_) vkDestroyPipeline(dev, skinPipeline_, nullptr);
    if (skinLayout_) vkDestroyPipelineLayout(dev, skinLayout_, nullptr);
    if (texPool_) vkDestroyDescriptorPool(dev, texPool_, nullptr);
    if (texSetLayout_) vkDestroyDescriptorSetLayout(dev, texSetLayout_, nullptr);
    for (auto& t : avTextures_) {
        if (t.sampler) vkDestroySampler(dev, t.sampler, nullptr);
        if (t.view) vkDestroyImageView(dev, t.view, nullptr);
        if (t.image) vkDestroyImage(dev, t.image, nullptr);
        if (t.memory) vkFreeMemory(dev, t.memory, nullptr);
    }
    ctx_->destroyBuffer(avVertexBuf_);
    ctx_->destroyBuffer(avIndexBuf_);
    ctx_->destroyBuffer(jointBuf_);
    if (fence_) vkDestroyFence(dev, fence_, nullptr);
    if (cmdPool_) vkDestroyCommandPool(dev, cmdPool_, nullptr);
    if (pipeline_) vkDestroyPipeline(dev, pipeline_, nullptr);
    if (pipelineLayout_) vkDestroyPipelineLayout(dev, pipelineLayout_, nullptr);
    if (descPool_) vkDestroyDescriptorPool(dev, descPool_, nullptr);
    if (setLayout_) vkDestroyDescriptorSetLayout(dev, setLayout_, nullptr);
    for (auto fb : framebuffers_) vkDestroyFramebuffer(dev, fb, nullptr);
    for (auto v : colorViews_) vkDestroyImageView(dev, v, nullptr);
    if (depthView_) vkDestroyImageView(dev, depthView_, nullptr);
    if (depthImage_) vkDestroyImage(dev, depthImage_, nullptr);
    if (depthMemory_) vkFreeMemory(dev, depthMemory_, nullptr);
    if (renderPass_) vkDestroyRenderPass(dev, renderPass_, nullptr);
    ctx_->destroyBuffer(vertexBuf_);
    ctx_->destroyBuffer(indexBuf_);
    ctx_->destroyBuffer(uniformBuf_);
    *this = Renderer();
}

// ---------------------------------------------------------------------------------------------
// Skinned avatar
// ---------------------------------------------------------------------------------------------
bool Renderer::createTexture(const GltfImage& img, bool clampToEdge, GpuTexture& out) {
    VkDevice dev = ctx_->device;
    const uint32_t w = (uint32_t)img.width, h = (uint32_t)img.height;
    uint32_t mips = 1;
    for (uint32_t m = std::max(w, h); m > 1; m >>= 1) ++mips;

    VkContext::Buffer staging;
    if (!ctx_->createHostBuffer((VkDeviceSize)w * h * 4, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, staging)) return false;
    std::memcpy(staging.mapped, img.rgba.data(), (size_t)w * h * 4);

    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = VK_FORMAT_R8G8B8A8_SRGB;
    ici.extent = {w, h, 1};
    ici.mipLevels = mips;
    ici.arrayLayers = 1;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_TRANSFER_SRC_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    if (vkCreateImage(dev, &ici, nullptr, &out.image) != VK_SUCCESS) return false;
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(dev, out.image, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = ctx_->findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    if (mai.memoryTypeIndex == UINT32_MAX || vkAllocateMemory(dev, &mai, nullptr, &out.memory) != VK_SUCCESS) return false;
    vkBindImageMemory(dev, out.image, out.memory, 0);

    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = cmdPool_;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(dev, &cai, &cmd);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    bi.flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT;
    vkBeginCommandBuffer(cmd, &bi);

    auto barrier = [&](uint32_t baseMip, uint32_t count, VkImageLayout o, VkImageLayout n, VkAccessFlags sa, VkAccessFlags da,
                       VkPipelineStageFlags ss, VkPipelineStageFlags ds) {
        VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
        b.srcAccessMask = sa;
        b.dstAccessMask = da;
        b.oldLayout = o;
        b.newLayout = n;
        b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
        b.image = out.image;
        b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, baseMip, count, 0, 1};
        vkCmdPipelineBarrier(cmd, ss, ds, 0, 0, nullptr, 0, nullptr, 1, &b);
    };
    barrier(0, mips, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 0, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
    VkBufferImageCopy region{};
    region.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    region.imageExtent = {w, h, 1};
    vkCmdCopyBufferToImage(cmd, staging.buffer, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);

    int32_t mw = (int32_t)w, mh = (int32_t)h;
    for (uint32_t i = 1; i < mips; ++i) {  // blit each level from the previous one
        barrier(i - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
                VK_ACCESS_TRANSFER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT);
        VkImageBlit blit{};
        blit.srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i - 1, 0, 1};
        blit.srcOffsets[1] = {mw, mh, 1};
        int32_t nw = std::max(1, mw / 2), nh = std::max(1, mh / 2);
        blit.dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, i, 0, 1};
        blit.dstOffsets[1] = {nw, nh, 1};
        vkCmdBlitImage(cmd, out.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, out.image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &blit,
                       VK_FILTER_LINEAR);
        barrier(i - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_READ_BIT,
                VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
        mw = nw;
        mh = nh;
    }
    barrier(mips - 1, 1, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL, VK_ACCESS_TRANSFER_WRITE_BIT,
            VK_ACCESS_SHADER_READ_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    vkQueueSubmit(ctx_->queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(ctx_->queue);
    vkFreeCommandBuffers(dev, cmdPool_, 1, &cmd);
    ctx_->destroyBuffer(staging);

    VkImageViewCreateInfo vi{VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO};
    vi.image = out.image;
    vi.viewType = VK_IMAGE_VIEW_TYPE_2D;
    vi.format = VK_FORMAT_R8G8B8A8_SRGB;
    vi.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, mips, 0, 1};
    if (vkCreateImageView(dev, &vi, nullptr, &out.view) != VK_SUCCESS) return false;
    VkSamplerCreateInfo sci{VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO};
    sci.magFilter = sci.minFilter = VK_FILTER_LINEAR;
    sci.mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR;
    sci.addressModeU = sci.addressModeV = sci.addressModeW = clampToEdge ? VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE : VK_SAMPLER_ADDRESS_MODE_REPEAT;
    sci.maxLod = (float)mips;
    return vkCreateSampler(dev, &sci, nullptr, &out.sampler) == VK_SUCCESS;
}

bool Renderer::ensureTexturedLayout() {
    if (skinLayout_) return true;
    VkDevice dev = ctx_->device;
    VkDescriptorSetLayoutBinding tb{0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo tl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    tl.bindingCount = 1;
    tl.pBindings = &tb;
    if (vkCreateDescriptorSetLayout(dev, &tl, nullptr, &texSetLayout_) != VK_SUCCESS) return false;
    VkDescriptorSetLayout layouts[2] = {setLayout_, texSetLayout_};
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pli.setLayoutCount = 2;
    pli.pSetLayouts = layouts;
    pli.pushConstantRangeCount = 1;
    pli.pPushConstantRanges = &pcr;
    return vkCreatePipelineLayout(dev, &pli, nullptr, &skinLayout_) == VK_SUCCESS;
}

bool Renderer::initAvatar(const GltfSkinnedModel& m) {
    VkDevice dev = ctx_->device;
    const size_t vbytes = m.vertices.size() * sizeof(SkinVertex), ibytes = m.indices.size() * sizeof(uint32_t);
    if (!ctx_->createHostBuffer(vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, avVertexBuf_) ||
        !ctx_->createHostBuffer(ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, avIndexBuf_))
        return false;
    std::memcpy(avVertexBuf_.mapped, m.vertices.data(), vbytes);
    std::memcpy(avIndexBuf_.mapped, m.indices.data(), ibytes);

    // One texture per material (a 1x1 white texture if a material has none).
    GltfImage white;
    white.width = white.height = 1;
    white.rgba = {255, 255, 255, 255};
    avTextures_.resize(m.materials.size());
    for (size_t i = 0; i < m.materials.size(); ++i) {
        const GltfMaterial& gm = m.materials[i];
        bool has = gm.baseColorImage >= 0 && !m.images[gm.baseColorImage].rgba.empty();
        if (!createTexture(has ? m.images[gm.baseColorImage] : white, has ? gm.clampToEdge : true, avTextures_[i])) {
            LOGE("Avatar texture %zu failed", i);
            return false;
        }
    }

    if (!ensureTexturedLayout()) return false;
    uint32_t nmat = (uint32_t)std::max<size_t>(1, m.materials.size());
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, nmat};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = nmat;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dpi, nullptr, &texPool_);
    avatarSets_.resize(m.materials.size());
    for (size_t i = 0; i < m.materials.size(); ++i) {
        VkDescriptorSetAllocateInfo a{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        a.descriptorPool = texPool_;
        a.descriptorSetCount = 1;
        a.pSetLayouts = &texSetLayout_;
        vkAllocateDescriptorSets(dev, &a, &avatarSets_[i]);
        VkDescriptorImageInfo ii{avTextures_[i].sampler, avTextures_[i].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = avatarSets_[i];
        w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w.pImageInfo = &ii;
        vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);
    }

    VkShaderModule vs = makeShader(skin_vert_spv, skin_vert_spv_size);
    VkShaderModule fs = makeShader(skin_frag_spv, skin_frag_spv_size);
    VkVertexInputBindingDescription vb{0, sizeof(SkinVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[5] = {
        {0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(SkinVertex, pos)},
        {1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(SkinVertex, normal)},
        {2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(SkinVertex, uv)},
        {3, 0, VK_FORMAT_R8G8B8A8_UINT, (uint32_t)offsetof(SkinVertex, joints)},
        {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, (uint32_t)offsetof(SkinVertex, weights)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 5;
    vi.pVertexAttributeDescriptions = va;
    skinPipeline_ = makePipeline(vs, fs, vi, skinLayout_);
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    if (!skinPipeline_) return false;

    for (const GltfPrimitive& p : m.primitives)
        avPrims_.push_back({p.firstIndex, p.indexCount, p.material, p.materialName.find("Head") != std::string::npos, (p.material >= 0 && m.materials[p.material].name.find("Fur") != std::string::npos) || p.materialName.find("Fur") != std::string::npos});
    avatarReady_ = true;
    LOGI("Avatar uploaded: %zu verts, %zu tris, %zu materials", m.vertices.size(), m.indices.size() / 3, m.materials.size());
    return true;
}

// ---------------------------------------------------------------------------------------------
// Static level (the cave map)
// ---------------------------------------------------------------------------------------------
bool Renderer::ensureLevelPipeline() {
    if (levelPipeline_) return true;
    VkDevice dev = ctx_->device;
    if (!ensureTexturedLayout()) return false;
    VkShaderModule vs = makeShader(level_vert_spv, level_vert_spv_size);
    VkShaderModule fs = makeShader(level_frag_spv, level_frag_spv_size);
    VkVertexInputBindingDescription vb{0, sizeof(StaticVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, normal)},
                                               {2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(StaticVertex, uv)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = va;
    levelPipeline_ = makePipeline(vs, fs, vi, skinLayout_, VK_CULL_MODE_NONE);  // the cave is authored double-sided
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    if (!levelPipeline_) return false;

    return true;
}

bool Renderer::initLevel(const GltfStaticModel& m) {
    VkDevice dev = ctx_->device;
    if (!ensureTexturedLayout()) return false;
    const size_t vbytes = m.vertices.size() * sizeof(StaticVertex), ibytes = m.indices.size() * sizeof(uint32_t);
    if (!ctx_->createHostBuffer(vbytes, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, lvVertexBuf_) ||
        !ctx_->createHostBuffer(ibytes, VK_BUFFER_USAGE_INDEX_BUFFER_BIT, lvIndexBuf_))
        return false;
    std::memcpy(lvVertexBuf_.mapped, m.vertices.data(), vbytes);
    std::memcpy(lvIndexBuf_.mapped, m.indices.data(), ibytes);

    // One texture per used image, plus one shared 1x1 white for untextured materials (slot images.size()).
    GltfImage white;
    white.width = white.height = 1;
    white.rgba = {255, 255, 255, 255};
    lvTextures_.resize(m.images.size() + 1);
    for (size_t i = 0; i < m.images.size(); ++i) {
        if (m.images[i].rgba.empty()) continue;
        if (!createTexture(m.images[i], false, lvTextures_[i])) {
            LOGE("Level texture %zu failed", i);
            return false;
        }
    }
    if (!createTexture(white, true, lvTextures_.back())) return false;

    const uint32_t nsets = (uint32_t)lvTextures_.size();
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, nsets};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = nsets;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dpi, nullptr, &levelPool_);
    levelSets_.resize(nsets);
    for (uint32_t i = 0; i < nsets; ++i) {
        if (!lvTextures_[i].view) continue;
        VkDescriptorSetAllocateInfo a{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
        a.descriptorPool = levelPool_;
        a.descriptorSetCount = 1;
        a.pSetLayouts = &texSetLayout_;
        vkAllocateDescriptorSets(dev, &a, &levelSets_[i]);
        VkDescriptorImageInfo ii{lvTextures_[i].sampler, lvTextures_[i].view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
        VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
        w.dstSet = levelSets_[i];
        w.descriptorCount = 1;
        w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        w.pImageInfo = &ii;
        vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);
    }

    if (!ensureLevelPipeline()) return false;

    for (const GltfPrimitive& p : m.primitives) {
        LevelPrim lp{p.firstIndex, p.indexCount, (int)m.images.size(), glm::vec4(1.0f), glm::vec3(0.0f), p.object};
        if (p.material >= 0) {
            const GltfMaterial& gm = m.materials[p.material];
            lp.color = gm.baseColor;
            lp.emissive = gm.emissive;
            if (gm.name == "DarkRock") lp.color.a = 0.5f;  // flag for level.frag: map this texture from world space
            if (gm.baseColorImage >= 0 && !m.images[gm.baseColorImage].rgba.empty()) lp.materialSet = gm.baseColorImage;
        }
        if (lp.object) lp.color.a = 1.0f;
        lvPrims_.push_back(lp);
    }
    levelReady_ = true;
    LOGI("Level uploaded: %zu verts, %zu tris, %zu draws, %zu textures", m.vertices.size(), m.indices.size() / 3, m.primitives.size(), m.images.size());
    return true;
}

// ---------------------------------------------------------------------------------------------
// Decor (procedural scenery) and the mirror
// ---------------------------------------------------------------------------------------------
bool Renderer::createDecorSlot(DecorSlot& slot, uint32_t vcap, uint32_t icap) {
    slot.vcap = std::max(vcap, 4u);
    slot.icap = std::max(icap, 6u);
    return ctx_->createHostBuffer((VkDeviceSize)slot.vcap * sizeof(StaticVertex), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, slot.vb) &&
           ctx_->createHostBuffer((VkDeviceSize)slot.icap * sizeof(uint32_t), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, slot.ib);
}

void Renderer::writeDecorSlot(DecorSlot& slot, const DecorMesh& mesh, const MirrorSetup* mirror) {
    const uint32_t nv = (uint32_t)std::min<size_t>(mesh.vertices.size(), slot.vcap);
    StaticVertex* vd = (StaticVertex*)slot.vb.mapped;
    if (mirror) {
        const glm::vec3 n = mirror->normal;
        const float d = glm::dot(n, mirror->center);
        for (uint32_t i = 0; i < nv; ++i) {
            StaticVertex v = mesh.vertices[i];
            v.pos -= 2.0f * (glm::dot(n, v.pos) - d) * n;
            v.normal -= 2.0f * glm::dot(n, v.normal) * n;
            vd[i] = v;
        }
    } else {
        std::memcpy(vd, mesh.vertices.data(), nv * sizeof(StaticVertex));
    }
    uint32_t* id = (uint32_t*)slot.ib.mapped;
    uint32_t n = 0;
    auto put = [&](const std::vector<uint32_t>& src, uint32_t& count) {
        const uint32_t first = n;
        for (size_t i = 0; i + 2 < src.size(); i += 3) {  // whole triangles only, and only ones that fit
            if (n + 3 > slot.icap || src[i] >= nv || src[i + 1] >= nv || src[i + 2] >= nv) continue;
            id[n++] = src[i];
            id[n++] = src[i + 1];
            id[n++] = src[i + 2];
        }
        count = n - first;
        return first;
    };
    put(mesh.solid, slot.solidCount);
    slot.glowFirst = put(mesh.glow, slot.glowCount);
    if (mesh.vertices.size() > slot.vcap) LOGW("Decor slot overflow: %zu vertices for %u", mesh.vertices.size(), slot.vcap);
}

void Renderer::drawDecorSlot(const DecorSlot& slot) {
    if (!slot.solidCount && !slot.glowCount) return;
    VkDeviceSize zero = 0;
    vkCmdBindVertexBuffers(cmd_, 0, 1, &slot.vb.buffer, &zero);
    vkCmdBindIndexBuffer(cmd_, slot.ib.buffer, 0, VK_INDEX_TYPE_UINT32);
    if (slot.solidCount) {
        Push p{glm::mat4(1.0f), glm::vec4(1.0f), glm::vec4(0.0f)};
        vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
        vkCmdDrawIndexed(cmd_, slot.solidCount, 1, 0, 0, 0);
    }
    if (slot.glowCount) {
        Push p{glm::mat4(1.0f), glm::vec4(1.0f), glm::vec4(0.0f, 0.0f, 0.0f, 1.0f)};  // self-lit: the colour added on top
        vkCmdPushConstants(cmd_, skinLayout_, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(p), &p);
        vkCmdDrawIndexed(cmd_, slot.glowCount, 1, slot.glowFirst, 0, 0);
    }
}

void Renderer::updateDynamicDecor(const DecorMesh& mesh) {
    pendingDyn_ = mesh;
    pendingDynValid_ = true;
}

bool Renderer::initBeam(const DecorMesh& mesh, float yBottom, float yTop) {
    if (!decorReady_ || !createDecorSlot(beamDecor_, (uint32_t)mesh.vertices.size(), (uint32_t)mesh.solid.size())) return false;
    writeDecorSlot(beamDecor_, mesh, nullptr);
    beamDecor_.glowCount = 0;
    beamY_[0] = yBottom;
    beamY_[1] = yTop;
    VkDevice dev = ctx_->device;
    VkShaderModule vs = makeShader(level_vert_spv, level_vert_spv_size);
    VkShaderModule fs = makeShader(beam_frag_spv, beam_frag_spv_size);
    VkVertexInputBindingDescription vb{0, sizeof(StaticVertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, normal)},
                                               {2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(StaticVertex, uv)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 3;
    vi.pVertexAttributeDescriptions = va;
    beamPipeline_ = makePipeline(vs, fs, vi, skinLayout_, VK_CULL_MODE_NONE, true);
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    return beamPipeline_ != VK_NULL_HANDLE;
}

bool Renderer::initDecor(const GltfImage& palette, const std::vector<DecorMesh>& zones, uint32_t dynVertexCap, uint32_t dynIndexCap) {
    VkDevice dev = ctx_->device;
    if (!ensureLevelPipeline()) return false;
    zoneDecor_.assign(std::max<size_t>(zones.size(), 1), DecorSlot{});
    size_t totalV = 0, totalT = 0;
    for (size_t z = 0; z < zones.size(); ++z) {
        const DecorMesh& m = zones[z];
        if (!createDecorSlot(zoneDecor_[z], (uint32_t)m.vertices.size(), (uint32_t)(m.solid.size() + m.glow.size()))) return false;
        writeDecorSlot(zoneDecor_[z], m, nullptr);
        totalV += m.vertices.size();
        totalT += (m.solid.size() + m.glow.size()) / 3;
    }
    if (!createDecorSlot(dynDecor_, dynVertexCap, dynIndexCap) || !createDecorSlot(hatDecor_, 8192, 24576)) return false;
    dynDecor_.solidCount = dynDecor_.glowCount = hatDecor_.solidCount = hatDecor_.glowCount = 0;

    if (!createTexture(palette, true, decorPalette_)) return false;
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    VkDescriptorPoolCreateInfo dpi{VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO};
    dpi.maxSets = 1;
    dpi.poolSizeCount = 1;
    dpi.pPoolSizes = &ps;
    vkCreateDescriptorPool(dev, &dpi, nullptr, &decorPool_);
    VkDescriptorSetAllocateInfo a{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO};
    a.descriptorPool = decorPool_;
    a.descriptorSetCount = 1;
    a.pSetLayouts = &texSetLayout_;
    vkAllocateDescriptorSets(dev, &a, &decorSet_);
    VkDescriptorImageInfo ii{decorPalette_.sampler, decorPalette_.view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet w{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    w.dstSet = decorSet_;
    w.descriptorCount = 1;
    w.descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
    w.pImageInfo = &ii;
    vkUpdateDescriptorSets(dev, 1, &w, 0, nullptr);

    // Mirror pipelines: same vertex shaders, the clipping fragment shader, and culling matched to the reflection.
    VkShaderModule fs = makeShader(mirror_frag_spv, mirror_frag_spv_size);
    {
        VkShaderModule vs = makeShader(level_vert_spv, level_vert_spv_size);
        VkVertexInputBindingDescription vb{0, sizeof(StaticVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription va[3] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, pos)},
                                                   {1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(StaticVertex, normal)},
                                                   {2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(StaticVertex, uv)}};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vi.vertexBindingDescriptionCount = 1;
        vi.pVertexBindingDescriptions = &vb;
        vi.vertexAttributeDescriptionCount = 3;
        vi.pVertexAttributeDescriptions = va;
        levelMirrorPipeline_ = makePipeline(vs, fs, vi, skinLayout_, VK_CULL_MODE_NONE);
        vkDestroyShaderModule(dev, vs, nullptr);
    }
    if (avatarReady_) {
        VkShaderModule vs = makeShader(skin_vert_spv, skin_vert_spv_size);
        VkVertexInputBindingDescription vb{0, sizeof(SkinVertex), VK_VERTEX_INPUT_RATE_VERTEX};
        VkVertexInputAttributeDescription va[5] = {
            {0, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(SkinVertex, pos)},
            {1, 0, VK_FORMAT_R32G32B32_SFLOAT, (uint32_t)offsetof(SkinVertex, normal)},
            {2, 0, VK_FORMAT_R32G32_SFLOAT, (uint32_t)offsetof(SkinVertex, uv)},
            {3, 0, VK_FORMAT_R8G8B8A8_UINT, (uint32_t)offsetof(SkinVertex, joints)},
            {4, 0, VK_FORMAT_R32G32B32A32_SFLOAT, (uint32_t)offsetof(SkinVertex, weights)}};
        VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
        vi.vertexBindingDescriptionCount = 1;
        vi.pVertexBindingDescriptions = &vb;
        vi.vertexAttributeDescriptionCount = 5;
        vi.pVertexAttributeDescriptions = va;
        skinMirrorPipeline_ = makePipeline(vs, fs, vi, skinLayout_, VK_CULL_MODE_FRONT_BIT);  // a reflection flips the winding
        vkDestroyShaderModule(dev, vs, nullptr);
    }
    vkDestroyShaderModule(dev, fs, nullptr);
    decorReady_ = levelMirrorPipeline_ != VK_NULL_HANDLE;
    LOGI("Decor uploaded: %zu zones, %zu verts, %zu tris (dynamic cap %u verts)", zones.size(), totalV, totalT, dynVertexCap);
    return decorReady_;
}

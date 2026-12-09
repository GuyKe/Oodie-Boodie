#include "renderer.h"

#include <cmath>
#include <cstring>

#include "common/log.h"
#include "scene_frag_spv.h"
#include "scene_vert_spv.h"

namespace {
struct FrameUbo {
    glm::mat4 viewProj[2];
    glm::vec4 lightDir;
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

    // ---- descriptors / uniform buffer ----
    if (!ctx_->createHostBuffer(sizeof(FrameUbo), VK_BUFFER_USAGE_UNIFORM_BUFFER_BIT, uniformBuf_)) return false;
    VkDescriptorSetLayoutBinding b{0, VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, nullptr};
    VkDescriptorSetLayoutCreateInfo dsl{VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO};
    dsl.bindingCount = 1;
    dsl.pBindings = &b;
    vkCreateDescriptorSetLayout(dev, &dsl, nullptr, &setLayout_);
    VkDescriptorPoolSize ps{VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER, 1};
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
    VkDescriptorBufferInfo dbi{uniformBuf_.buffer, 0, sizeof(FrameUbo)};
    VkWriteDescriptorSet wr{VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET};
    wr.dstSet = descSet_;
    wr.descriptorCount = 1;
    wr.descriptorType = VK_DESCRIPTOR_TYPE_UNIFORM_BUFFER;
    wr.pBufferInfo = &dbi;
    vkUpdateDescriptorSets(dev, 1, &wr, 0, nullptr);

    // ---- pipeline ----
    VkPushConstantRange pcr{VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Push)};
    VkPipelineLayoutCreateInfo pli{VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO};
    pli.setLayoutCount = 1;
    pli.pSetLayouts = &setLayout_;
    pli.pushConstantRangeCount = 1;
    pli.pPushConstantRanges = &pcr;
    vkCreatePipelineLayout(dev, &pli, nullptr, &pipelineLayout_);

    VkShaderModule vs = makeShader(scene_vert_spv, scene_vert_spv_size);
    VkShaderModule fs = makeShader(scene_frag_spv, scene_frag_spv_size);
    VkPipelineShaderStageCreateInfo stages[2]{};
    stages[0] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_VERTEX_BIT, vs, "main", nullptr};
    stages[1] = {VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, nullptr, 0, VK_SHADER_STAGE_FRAGMENT_BIT, fs, "main", nullptr};
    VkVertexInputBindingDescription vb{0, sizeof(Vertex), VK_VERTEX_INPUT_RATE_VERTEX};
    VkVertexInputAttributeDescription va[2] = {{0, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, pos)},
                                               {1, 0, VK_FORMAT_R32G32B32_SFLOAT, offsetof(Vertex, normal)}};
    VkPipelineVertexInputStateCreateInfo vi{VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO};
    vi.vertexBindingDescriptionCount = 1;
    vi.pVertexBindingDescriptions = &vb;
    vi.vertexAttributeDescriptionCount = 2;
    vi.pVertexAttributeDescriptions = va;
    VkPipelineInputAssemblyStateCreateInfo ia{VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO};
    ia.topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST;
    VkPipelineViewportStateCreateInfo vp{VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO};
    vp.viewportCount = 1;
    vp.scissorCount = 1;
    VkPipelineRasterizationStateCreateInfo rs{VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO};
    rs.polygonMode = VK_POLYGON_MODE_FILL;
    rs.cullMode = VK_CULL_MODE_BACK_BIT;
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
    gp.layout = pipelineLayout_;
    gp.renderPass = renderPass_;
    VkResult pr = vkCreateGraphicsPipelines(dev, VK_NULL_HANDLE, 1, &gp, nullptr, &pipeline_);
    vkDestroyShaderModule(dev, vs, nullptr);
    vkDestroyShaderModule(dev, fs, nullptr);
    if (pr != VK_SUCCESS) {
        LOGE("Pipeline creation failed (%d)", (int)pr);
        return false;
    }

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
    ubo.lightDir = glm::vec4(scene.lightDir, 0.0f);
    std::memcpy(uniformBuf_.mapped, &ubo, sizeof(ubo));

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

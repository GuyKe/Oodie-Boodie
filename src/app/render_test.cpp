#include "render_test.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/game.h"
#include "avatar/avatar_asset.h"
#include "avatar/gorilla_avatar.h"
#include "common/log.h"
#include "render/renderer.h"
#include "render/xr_math.h"
#include "level.h"
#include "scene.h"

namespace {
struct GameOpts {
    int door = -1;          // -1: the hub
    float seconds = 0;      // simulated before the picture
    glm::vec3 cam{0}, at{0};
    bool hasCam = false;
    bool third = false;
};

int runImpl(const char* outPath, bool thirdPerson, const GameOpts* go) {
    VkContext vk;
    if (!vk.createStandalone()) return 1;
    const VkFormat fmt = VK_FORMAT_R8G8B8A8_SRGB;
    const VkExtent2D ext{800, 800};


    VkImageCreateInfo ici{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ici.imageType = VK_IMAGE_TYPE_2D;
    ici.format = fmt;
    ici.extent = {ext.width, ext.height, 1};
    ici.mipLevels = 1;
    ici.arrayLayers = 2;
    ici.samples = VK_SAMPLE_COUNT_1_BIT;
    ici.tiling = VK_IMAGE_TILING_OPTIMAL;
    ici.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    ici.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VkImage image;
    vkCreateImage(vk.device, &ici, nullptr, &image);
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(vk.device, image, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = vk.findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    VkDeviceMemory mem;
    vkAllocateMemory(vk.device, &mai, nullptr, &mem);
    vkBindImageMemory(vk.device, image, mem, 0);

    Renderer r;
    if (!r.init(&vk, fmt, ext, {image})) return 1;


    glm::vec3 head(0, 0.35f, 1.0f);
    const glm::vec3 fwd0(0, 0, -1);
    glm::vec3 fwd = fwd0;
    SceneFrame scene;
    GltfSkinnedModel model;
    GorillaAvatar avatar;
    std::string err;
    CollisionWorld cw;
    static Game game;
    glm::vec3 hands[2];
    XrFrame f;
    const float half = thirdPerson ? 0.5f : 0.7853982f;
    if (go) {
        thirdPerson = go->third || go->hasCam;
        game.init(Progress(), 1, 7);
        game.setWorld(&cw);
        if (!r.initLevel(dummyLevelModel())) return 1;
        if (!loadGorillaModel(model, &err) || !avatar.init(&model) || !r.initAvatar(model)) { LOGE("avatar setup failed: %s", err.c_str()); return 1; }
        std::vector<DecorMesh> zones;
        game.buildStatic(zones);
        if (!r.initDecor(decorPaletteImage(), zones, 90000, 270000)) { LOGE("decor setup failed"); return 1; }
        std::vector<glm::vec3> p; std::vector<uint32_t> ix;
        game.takeStaticCollision(p, ix); cw.setMesh(p, ix);
        game.takeExtraCollision(p, ix); cw.setExtraMesh(p, ix);
        head = glm::vec3(0, 1.4f, 3.0f);
        if (go->door >= 0) game.startMode(go->door);
        Game::Input in;
        in.dt = 1.0f / 72.0f;
        in.head = head;
        in.headFwd = fwd;
        for (int k = 0; k < 2; ++k) { in.hands[k].active = true; in.hands[k].rot = glm::quat(1, 0, 0, 0); }
        const int steps = (int)(go->seconds * 72) + (go->door >= 0 ? 80 : 4);
        for (int i = 0; i < steps; ++i) {
            in.hands[0].pos = head + glm::vec3(-0.25f, -0.4f, -0.35f);
            in.hands[1].pos = head + glm::vec3(0.30f, -0.4f, -0.35f);
            game.update(in);
            for (const GameEvent& e : game.takeEvents()) {
                if (e.type == GameEvent::Teleport) { head = e.pos + glm::vec3(0, 1.45f, 0); in.head = head; }
            }
            if (game.takeStaticCollision(p, ix)) cw.setMesh(p, ix);
            if (game.takeExtraCollision(p, ix)) cw.setExtraMesh(p, ix);
        }
        if (const char* h = std::getenv("OODIE_HEAD")) std::sscanf(h, "%f,%f,%f", &head.x, &head.y, &head.z);
        if (const char* h = std::getenv("OODIE_FWD")) { std::sscanf(h, "%f,%f,%f", &fwd.x, &fwd.y, &fwd.z); fwd = glm::normalize(fwd); }
        hands[0] = head + glm::vec3(-0.28f, -0.55f, -0.4f);
        hands[1] = head + glm::vec3(0.3f, -0.5f, -0.45f);
        glm::vec3 camPos = go->cam, camAt = go->at;
        for (int e = 0; e < 2; ++e) {
            const glm::vec3 off(e == 0 ? -0.032f : 0.032f, 0, 0);
            if (thirdPerson) f.eyes[e].view = glm::lookAt(camPos + off, camAt, glm::vec3(0, 1, 0));
            else f.eyes[e].view = glm::lookAt(head + off, head + fwd + off, glm::vec3(0, 1, 0));
            f.eyes[e].proj = projectionFromFov(-half, half, half, -half, 0.05f, 200.0f);
        }
        buildScene(scene, f, false, true);
        DecorMesh dyn;
        game.buildDynamic(dyn, head, 1.0f);
        r.updateDynamicDecor(dyn);
        game.applyLighting(scene.eyePos[0], 1.0f, scene);
        avatar.pose(head, fwd, hands, scene.avatar, nullptr, nullptr);
        scene.avatar.drawHead = thirdPerson;
        scene.avatar.visible = game.playerVisible() && thirdPerson;
        scene.avatar.fur = game.avatarFur();
        scene.mirror = game.mirror(head);
        LOGI("zone %d, head %.1f %.1f %.1f, dynamic %zu vertices, collision %zu tris", game.zone(), head.x, head.y, head.z, dyn.vertices.size(), cw.mesh().triangleCount());
    } else {
        const glm::vec3 base = head - glm::vec3(0, 0.35f, 1.0f);
        hands[0] = base + glm::vec3(-0.28f, 0.05f, 0.45f);
        hands[1] = base + glm::vec3(0.55f, 0.55f, 0.55f);
        glm::vec3 camPos = base + glm::vec3(1.5f, 0.95f, 2.7f), camAt = base + glm::vec3(0.0f, 0.4f, 0.9f);
        for (int e = 0; e < 2; ++e) {
            glm::vec3 eye = thirdPerson ? camPos : head + glm::vec3(e == 0 ? -0.032f : 0.032f, 0.0f, 0.0f);
            f.eyes[e].view = thirdPerson ? glm::lookAt(eye + glm::vec3(e == 0 ? -0.032f : 0.032f, 0, 0), camAt, glm::vec3(0, 1, 0)) : viewFromPose(eye, glm::quat(1, 0, 0, 0));
            f.eyes[e].proj = projectionFromFov(-half, half, half, -half, 0.05f, 200.0f);
        }
        buildScene(scene, f, false, false);
        if (!loadGorillaModel(model, &err) || !avatar.init(&model) || !r.initAvatar(model)) { LOGE("avatar setup failed: %s", err.c_str()); return 1; }
        avatar.pose(head, fwd, hands, scene.avatar, nullptr, nullptr);
        scene.avatar.drawHead = thirdPerson;
    }

    r.render(0, scene);
    vkQueueWaitIdle(vk.queue);

    // Copy both layers to a host buffer.
    const VkDeviceSize layerBytes = (VkDeviceSize)ext.width * ext.height * 4;
    VkContext::Buffer buf;
    vk.createHostBuffer(layerBytes * 2, VK_BUFFER_USAGE_TRANSFER_DST_BIT, buf);
    VkCommandPoolCreateInfo cpi{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cpi.queueFamilyIndex = vk.queueFamily;
    VkCommandPool pool;
    vkCreateCommandPool(vk.device, &cpi, nullptr, &pool);
    VkCommandBufferAllocateInfo cai{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    cai.commandPool = pool;
    cai.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    cai.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(vk.device, &cai, &cmd);
    VkCommandBufferBeginInfo bi{VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO};
    vkBeginCommandBuffer(cmd, &bi);
    VkImageMemoryBarrier b{VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER};
    b.srcAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_TRANSFER_READ_BIT;
    b.oldLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL;
    b.newLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL;
    b.srcQueueFamilyIndex = b.dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED;
    b.image = image;
    b.subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 2};
    vkCmdPipelineBarrier(cmd, VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, nullptr, 0, nullptr, 1, &b);
    VkBufferImageCopy regions[2]{};
    for (uint32_t l = 0; l < 2; ++l) {
        regions[l].bufferOffset = layerBytes * l;
        regions[l].imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, l, 1};
        regions[l].imageExtent = {ext.width, ext.height, 1};
    }
    vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buf.buffer, 2, regions);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    vkQueueSubmit(vk.queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(vk.queue);

    // Write side-by-side PPM (left eye | right eye).
    FILE* fp = std::fopen(outPath, "wb");
    if (!fp) {
        LOGE("Cannot write %s", outPath);
        return 1;
    }
    std::fprintf(fp, "P6\n%u %u\n255\n", ext.width * 2, ext.height);
    const uint8_t* px = (const uint8_t*)buf.mapped;
    std::vector<uint8_t> row(ext.width * 2 * 3);
    for (uint32_t y = 0; y < ext.height; ++y) {
        for (uint32_t eye = 0; eye < 2; ++eye)
            for (uint32_t x = 0; x < ext.width; ++x) {
                const uint8_t* s = px + layerBytes * eye + ((size_t)y * ext.width + x) * 4;
                uint8_t* d = &row[(eye * ext.width + x) * 3];
                d[0] = s[0], d[1] = s[1], d[2] = s[2];
            }
        std::fwrite(row.data(), 1, row.size(), fp);
    }
    std::fclose(fp);
    LOGI("Wrote %s (%ux%u, left|right eye)", outPath, ext.width * 2, ext.height);

    vkDestroyCommandPool(vk.device, pool, nullptr);
    vk.destroyBuffer(buf);
    r.shutdown();
    vkDestroyImage(vk.device, image, nullptr);
    vkFreeMemory(vk.device, mem, nullptr);
    vk.destroy();
    return 0;
}

}  // namespace

int runRenderTest(const char* outPath, bool thirdPerson) { return runImpl(outPath, thirdPerson, nullptr); }

// --render-game <out.ppm> <door|-1> <seconds> [camx,camy,camz,tx,ty,tz]: a mode as the headset would see it (or from a camera)
int runRenderGame(int argc, char** argv) {
    GameOpts go;
    const char* out = argc > 0 ? argv[0] : "render_game.ppm";
    if (argc > 1) go.door = std::atoi(argv[1]);
    if (argc > 2) go.seconds = (float)std::atof(argv[2]);
    if (argc > 3) { go.hasCam = std::sscanf(argv[3], "%f,%f,%f,%f,%f,%f", &go.cam.x, &go.cam.y, &go.cam.z, &go.at.x, &go.at.y, &go.at.z) == 6; }
    return runImpl(out, false, &go);
}

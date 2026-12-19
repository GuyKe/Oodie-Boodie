#include "render_test.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "avatar/avatar_asset.h"
#include "avatar/gorilla_avatar.h"
#include "common/log.h"
#include "render/renderer.h"
#include "render/xr_math.h"
#include "level.h"
#include "scene.h"
#include "story/ruins.h"
#include "story/deep.h"
#include "game/battle.h"
#include "game/menu.h"
#include "world/world_decor.h"
#include "map_build.h"
#include "story/story.h"
#include "story/lobby.h"
#include "story/horror.h"

int runRenderTest(const char* outPath, bool thirdPerson, bool map) {
    Ruins ruinsView;
    Deep deepView;
    for (int i = 0; i < MapLayout::kRuinRooms; ++i) {
        const MapLayout& ml = mapLayout();
        LOGI("room %d: x %.1f..%.1f y %.2f..%.2f z %.2f..%.2f", i, ml.ruinMin[i].x, ml.ruinMax[i].x, ml.ruinMin[i].y, ml.ruinMax[i].y, ml.ruinMin[i].z, ml.ruinMax[i].z);
    }
    VkContext vk;
    if (!vk.createStandalone()) return 1;
    const VkFormat fmt = VK_FORMAT_R8G8B8A8_SRGB;
    const VkExtent2D ext{640, 640};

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

    // Fake player: head 0.35 m above the ground at (0, 1) facing -Z, left hand planted on the ground ahead,
    // right hand raised and out to the side.
    glm::vec3 head(0, 0.35f, 1.0f);
    const glm::vec3 fwd(0, 0, -1);
    CollisionWorld cw;
    glm::vec3 spawn(0), mapLo(0), mapHi(0);
    if (map) {
        GltfStaticModel level;
        std::string merr;
        if (!loadMapModel(level, &merr) || !r.initLevel(level)) {
            LOGE("map setup failed: %s", merr.c_str());
            return 1;
        }
        buildMapCollision(level, cw);
        mapBounds(level, mapLo, mapHi);
        if (const char* sp = std::getenv("OODIE_SPAWN")) std::sscanf(sp, "%f,%f,%f", &spawn.x, &spawn.y, &spawn.z);
        else if (!findMapSpawn(cw, spawn)) {
            LOGE("no spawn point");
            return 1;
        }
        head = spawn + glm::vec3(0, 0.35f, 0);
    }
    // OODIE_STORY=rise|intro|arena|pellets|hit|court: play Snappy's story up to that moment (head stands 1.2 m up, as in the story test).
    Story story;
    HandIn storyHands[2];
    const char* storyAt = map ? std::getenv("OODIE_STORY") : nullptr;
    if (storyAt) {
        const MapLayout& L = mapLayout();
        story.init(L);
        head = L.tunnelEnd + glm::vec3(1.0f, 1.2f, 0);
        const std::string at = storyAt;
        using P = Story::Phase;
        P until = P::CLOSING;
        float extra = 1.5f;
        if (at == "rise") { until = P::RISE; extra = 1.0f; }
        else if (at == "intro") { until = P::INTRO; extra = 3.0f; }
        else if (at == "arena") { until = P::ARENA_TALK; extra = 3.5f; }
        else if (at == "pellets") { until = P::PELLETS; extra = 5.0f; }
        else if (at == "hit") { until = P::PELLETS; extra = 1.0f; }
        else if (at == "room2") { until = P::READY_TALK; extra = 1.5f; }
        else if (at == "battle") { until = P::B_INTRO; extra = 1.2f; }
        else if (at == "menu") { until = P::B_MENU; extra = 0.5f; }
        else if (at == "act") { until = P::B_ACT_MENU; extra = 0.5f; }
        else if (at == "skill") { until = P::B_SKILL; extra = 0.55f; }
        HandIn hands[2];
        hands[0].active = hands[1].active = true;
        float after = -1;
        bool part2 = at == "room2" || at == "battle" || at == "menu" || at == "act" || at == "skill";
        for (int i = 0; i < 60 * 300 && after < extra; ++i) {
            // stand still in part one (a pellet hit is quick); step out of the way... of nothing: just let it run
            if (part2 && story.phase() == P::WAIT2) head = L.tunnel2End + glm::vec3(1.0f, 1.2f, 0);
            if (story.phase() == P::PELLETS && part2) { head.z += 0.0f; }
            hands[0].pos = head + glm::vec3(-0.25f, -0.3f, -0.35f);
            hands[1].pos = head + glm::vec3(0.30f, -0.3f, -0.35f);
            hands[0].rot = hands[1].rot = glm::quatLookAt(glm::vec3(1, 0, 0), glm::vec3(0, 1, 0));
            story.setHands(hands);
            story.update(1.0f / 60.0f, head, glm::vec3(1, 0, 0), false);
            for (const StoryEvent& e : story.takeEvents())
                if (e.type == StoryEvent::Teleport) head = e.pos + glm::vec3(0, e.amount > 0.5f ? 1.5f : 0.35f + 0.85f, 0);
            if (story.phase() == P::B_MENU && (at == "act" || at == "skill")) story.activate(at == "act" ? Story::BTN_ACT : Story::BTN_FIGHT);
            if (story.phase() == until && after < 0) after = 0;
            if (after >= 0) after += 1.0f / 60.0f;
        }
        spawn = head - glm::vec3(0, 1.2f, 0);
        storyHands[0] = hands[0];
        storyHands[1] = hands[1];
    }
    LOGI("head %.2f %.2f %.2f", head.x, head.y, head.z);
    const glm::vec3 base = head - glm::vec3(0, 0.35f, 1.0f);  // the default scene shifted to where the player stands
    const glm::vec3 hands[2] = {base + glm::vec3(-0.28f, 0.05f, 0.45f), base + glm::vec3(0.55f, 0.55f, 0.55f)};
    // Dev aid: OODIE_CAM="x,y,z,tx,ty,tz" overrides the third-person camera position and look-at target.
    glm::vec3 camPos = base + glm::vec3(1.5f, 0.95f, 2.7f), camAt = base + glm::vec3(0.0f, 0.4f, 0.9f);
    if (const char* c = std::getenv("OODIE_CAM")) std::sscanf(c, "%f,%f,%f,%f,%f,%f", &camPos.x, &camPos.y, &camPos.z, &camAt.x, &camAt.y, &camAt.z);
    XrFrame f;
    const float half = thirdPerson ? 0.5f : 0.7853982f;
    for (int e = 0; e < 2; ++e) {
        glm::vec3 eye = thirdPerson ? camPos : head + glm::vec3(e == 0 ? -0.032f : 0.032f, 0.0f, 0.0f);
        f.eyes[e].view = thirdPerson ? glm::lookAt(eye + glm::vec3(e == 0 ? -0.032f : 0.032f, 0, 0), camAt, glm::vec3(0, 1, 0))
                                     : viewFromPose(eye, glm::quat(1, 0, 0, 0));
        f.eyes[e].proj = projectionFromFov(-half, half, half, -half, 0.05f, 200.0f);
    }
    SceneFrame scene;
    buildScene(scene, f, false, map);

    GltfSkinnedModel model;
    GorillaAvatar avatar;
    std::string err;
    if (!loadGorillaModel(model, &err) || !avatar.init(&model) || !r.initAvatar(model)) {
        LOGE("avatar setup failed: %s", err.c_str());
        return 1;
    }
    Hub hub;
    if (map) {
        Profile prof;
        prof.name = "GUY";
        prof.cosmetic = COS_HELMET;
        if (const char* c = std::getenv("OODIE_COSMETIC")) prof.cosmetic = std::atoi(c);
        hub.setProfile(prof);
        DecorMesh decor;
        if (std::getenv("OODIE_HUB")) buildWorldDecor(cw, spawn, mapLo, mapHi, hub, decor);  // the hub is off by default, as in the app
        else {
            ruinsView.init(mapLayout());
            ruinsView.buildStatic(decor);
            deepView.init(mapLayout());
            { DecorMesh dd; deepView.buildStatic(dd); appendDecor(decor, dd); }
            { static Lobby lobbyView; lobbyView.init(); DecorMesh ld; lobbyView.buildStatic(ld); appendDecor(decor, ld); }
            { static Horror horrorView; horrorView.init(); DecorMesh hd; horrorView.buildStatic(hd); appendDecor(decor, hd); }
            decor.vertices.insert(decor.vertices.end(), 3, StaticVertex{glm::vec3(0.0f), glm::vec3(0, 1, 0), glm::vec2(0.0f)});
            decor.solid.insert(decor.solid.end(), {(uint32_t)decor.vertices.size() - 3, (uint32_t)decor.vertices.size() - 2, (uint32_t)decor.vertices.size() - 1});
        }
        LOGI("scatter: %d lanterns, %d arches, %d crate piles, %d signs, %zu verts", g_scatterStats.lanterns, g_scatterStats.arches, g_scatterStats.crates, g_scatterStats.signs, decor.vertices.size());
        if (!r.initDecor(decorPaletteImage(), decor, kDecorDynVertices, kDecorDynIndices)) {
            LOGE("decor setup failed");
            return 1;
        }
        if (std::getenv("OODIE_HUB") && std::getenv("OODIE_COMPUTER")) {  // power the computer on and type a name
            hub.press(hub.powerTarget());
            hub.press(hub.keyTarget('<')); hub.press(hub.keyTarget('<')); hub.press(hub.keyTarget('<'));
            for (char ch : std::string("BOBO")) hub.press(hub.keyTarget(ch));
        }
        {
            DecorMesh beam;
            buildShaftBeam(beam, mapLayout().shaftCenter.y);
            r.initBeam(beam, mapLayout().shaftCenter.y, mapLayout().shaftTop - 1.0f);
        }
        if (std::getenv("OODIE_HUB")) {
            DecorMesh dyn;
            hub.takeDynamicMesh(dyn);
            r.updateDynamicDecor(dyn);
        }
        if (std::getenv("OODIE_HUB")) scene.mirror = hub.mirror();
    }
    if (storyAt) {
        scene.objectVisible = story.snappyVisible();
        scene.objectModel = story.snappyMatrix();
        DecorMesh sd;
        buildStoryDecor(story, head, 0.0f, sd);
        {
            DecorMesh rd;
            ruinsView.buildDynamic(rd, head, 1.0f);
            appendDecor(sd, rd);
        }
        r.updateDynamicDecor(sd);
    } else if (map) {
        DecorMesh sd;
        ruinsView.buildDynamic(sd, head, 1.0f);
        DecorMesh dd;
        deepView.buildDynamic(dd, head, 1.0f);
        appendDecor(sd, dd);
        // OODIE_BATTLE=<enemy id>[,phase]: a fight in the arena, drawn from the player's side (phase: 0 menu, 1 enemy attack)
        if (const char* bs = std::getenv("OODIE_BATTLE")) {
            int en = 0, ph = 0;
            std::sscanf(bs, "%d,%d", &en, &ph);
            static Battle battle;
            BattleOptions bo;
            battle.start(&enemyDef(en), mapLayout(), bo);
            HandIn bh[2];
            bh[0].active = bh[1].active = true;
            glm::vec3 bhead = battle.arenaStart() + glm::vec3(0, 1.5f, 0);
            bh[0].pos = bhead + glm::vec3(-0.25f, -0.3f, -0.35f);
            bh[1].pos = bhead + glm::vec3(0.3f, -0.3f, -0.35f);
            bh[0].rot = bh[1].rot = glm::quatLookAt(glm::vec3(1, 0, 0), glm::vec3(0, 1, 0));
            battle.setHands(bh);
            for (int i = 0; i < 72 * 120; ++i) {
                battle.update(1.0f / 72.0f, bhead, glm::vec3(1, 0, 0), i % 10 == 0);
                battle.takeEvents();
                if (battle.phase() == Battle::P_MENU && ph == 0 && i > 72) break;
                if (battle.phase() == Battle::P_MENU && ph >= 1) battle.activate(Battle::MERCY_FLEE + 100);  // no-op
                if (battle.phase() == Battle::P_MENU && ph >= 1) battle.activate(Battle::BTN_ACT);
                if (battle.phase() == Battle::P_ACT_MENU && ph >= 1) battle.activate(Battle::ACT_BASE);  // CHECK
                if (battle.phase() == Battle::P_ENEMY && battle.turn() > 0 && battle.bullets().size() > (size_t)(ph * 6)) break;
            }
            head = bhead;
            DecorMesh bd;
            buildBattleDecor(battle, head, 1.0f, bd);
            appendDecor(sd, bd);
        }
        // OODIE_MENU=<screen number>: a menu panel in front of the player (1 title, 2 files, 3 avatar, 4 settings, 5 extras, 6 bestiary, 7 credits, 8 pause)
        if (const char* ms = std::getenv("OODIE_MENU")) {
            static SaveFile sf;
            sf.slots[0].used = true; sf.slots[0].star = 1; sf.slots[0].embers = 14; sf.slots[0].seconds = 3725; sf.slots[0].spared = 4; sf.slots[0].killed = 1;
            sf.slots[0].seen = 0x1f; sf.slots[0].sparedMask = 0x5; sf.slots[0].killedMask = 0x2;
            sf.settings.cosmetic = COS_CROWN;
            static Menu menu;
            menu.setSave(&sf);
            menu.open((Menu::Screen)std::atoi(ms), head, glm::vec3(0, 0, -1));
            if (std::atoi(ms) == Menu::SC_BESTIARY) menu.activate(Menu::BEST0 + 2);
            DecorMesh md;
            menu.buildDecor(head, 1.0f, md);
            appendDecor(sd, md);
        }
        // OODIE_LOBBY="x,y,z": the hub's moving parts as seen from that point (a hat on the plinths, a banner, a beaten door)
        if (const char* ls = std::getenv("OODIE_LOBBY")) {
            glm::vec3 le(300, 2, 0);
            std::sscanf(ls, "%f,%f,%f", &le.x, &le.y, &le.z);
            static Lobby lob;
            lob.init();
            lob.setCosmetic(COS_CROWN);
            lob.setBeaten(0x5u);
            lob.showBanner({"YOU FOUND THE EXIT.", "TIME 1:23"});
            DecorMesh lm;
            lob.buildDynamic(lm, le, 1.7f);
            LOGI("lobby dynamic: %zu vertices, %zu solid, %zu glow indices", lm.vertices.size(), lm.solid.size(), lm.glow.size());
            appendDecor(sd, lm);
        }
        // OODIE_HORROR="mode,x,y,z,seconds": a horror mode after that many seconds with the player standing at (x,y,z), darkness included
        if (const char* hs = std::getenv("OODIE_HORROR")) {
            int mode = 0;
            glm::vec3 hh(0, 1.6f, 0);
            float secs = 0;
            std::sscanf(hs, "%d,%f,%f,%f,%f", &mode, &hh.x, &hh.y, &hh.z, &secs);
            static Horror hz;
            hz.init();
            hz.begin(mode);
            HandIn hands2[2];
            for (float t = 0; t < secs; t += 0.05f) { hz.update(0.05f, hh, glm::vec3(0, 0, -1), hands2); hz.takeEvents(); }
            DecorMesh hm;
            hz.buildDynamic(hm, hh, 1.0f);
            LOGI("horror dynamic: %zu vertices", hm.vertices.size());
            appendDecor(sd, hm);
            hz.applyLighting(hh, 1.0f, scene);
            head = hh;
        }
        r.updateDynamicDecor(sd);
    }
    glm::quat rots[2] = {glm::quat(1, 0, 0, 0), glm::quat(1, 0, 0, 0)};
    if (std::getenv("OODIE_HANDROT")) {  // left hand rolled palm-down, right hand tipped up
        rots[0] = glm::angleAxis(glm::radians(90.0f), glm::vec3(0, 0, -1));
        rots[1] = glm::angleAxis(glm::radians(50.0f), glm::vec3(1, 0, 0));
    }
    avatar.pose(head, fwd, hands, scene.avatar, nullptr, rots);
    scene.avatar.drawHead = thirdPerson;
    if (map && std::getenv("OODIE_HUB")) {
        glm::vec3 top;
        float yaw;
        hatFrame(head, fwd, top, yaw);
        hub.buildHats(top, yaw, scene.hats);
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

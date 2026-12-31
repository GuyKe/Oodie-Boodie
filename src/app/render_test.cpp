#include "game/game.h"
#include "render_test.h"

#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include <glm/gtc/matrix_transform.hpp>

#include "common/log.h"
#include "game/map.h"
#include "game/rig.h"
#include "render/renderer.h"
#include "render/xr_math.h"

namespace {
bool writePpm(VkContext& vk, VkImage image, VkExtent2D ext, const char* path) {
    const VkDeviceSize bytes = (VkDeviceSize)ext.width * ext.height * 4;
    VkContext::Buffer buf;
    vk.createHostBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT, buf);
    VkCommandPoolCreateInfo cp{VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO};
    cp.queueFamilyIndex = vk.queueFamily;
    VkCommandPool pool;
    vkCreateCommandPool(vk.device, &cp, nullptr, &pool);
    VkCommandBufferAllocateInfo ca{VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO};
    ca.commandPool = pool;
    ca.level = VK_COMMAND_BUFFER_LEVEL_PRIMARY;
    ca.commandBufferCount = 1;
    VkCommandBuffer cmd;
    vkAllocateCommandBuffers(vk.device, &ca, &cmd);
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
    VkBufferImageCopy r{};
    r.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1};
    r.imageExtent = {ext.width, ext.height, 1};
    vkCmdCopyImageToBuffer(cmd, image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, buf.buffer, 1, &r);
    vkEndCommandBuffer(cmd);
    VkSubmitInfo si{VK_STRUCTURE_TYPE_SUBMIT_INFO};
    si.commandBufferCount = 1;
    si.pCommandBuffers = &cmd;
    vkQueueSubmit(vk.queue, 1, &si, VK_NULL_HANDLE);
    vkQueueWaitIdle(vk.queue);
    vkDestroyCommandPool(vk.device, pool, nullptr);
    FILE* fp = std::fopen(path, "wb");
    if (!fp) return false;
    std::fprintf(fp, "P6\n%u %u\n255\n", ext.width, ext.height);
    const uint8_t* px = (const uint8_t*)buf.mapped;
    std::vector<uint8_t> row((size_t)ext.width * ext.height * 3);
    for (size_t i = 0; i < (size_t)ext.width * ext.height; ++i) for (int c = 0; c < 3; ++c) row[i * 3 + c] = px[i * 4 + c];
    std::fwrite(row.data(), 1, row.size(), fp);
    std::fclose(fp);
    vk.destroyBuffer(buf);
    return true;
}
}  // namespace

ShotStage::ShotStage(int w, int h) : ext{(uint32_t)w, (uint32_t)h} {}
bool ShotStage::init() {
    if (!vk.createStandalone()) return false;
    VkImageCreateInfo ci{VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO};
    ci.imageType = VK_IMAGE_TYPE_2D;
    ci.format = VK_FORMAT_R8G8B8A8_SRGB;
    ci.extent = {ext.width, ext.height, 1};
    ci.mipLevels = 1;
    ci.arrayLayers = 2;
    ci.samples = VK_SAMPLE_COUNT_1_BIT;
    ci.usage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT;
    vkCreateImage(vk.device, &ci, nullptr, &image);
    VkMemoryRequirements mr;
    vkGetImageMemoryRequirements(vk.device, image, &mr);
    VkMemoryAllocateInfo mai{VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO};
    mai.allocationSize = mr.size;
    mai.memoryTypeIndex = vk.findMemoryType(mr.memoryTypeBits, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    vkAllocateMemory(vk.device, &mai, nullptr, &mem);
    vkBindImageMemory(vk.device, image, mem, 0);
    return r.init(&vk, ci.format, ext, {image}) && r.loadAssets();
}
void ShotStage::camera(SceneFrame& s, const glm::vec3& eye, const glm::vec3& at, float halfFov) {
    const float a = (float)ext.width / ext.height, t = std::atan(std::tan(halfFov) * a);
    for (int e = 0; e < 2; ++e) {
        const glm::mat4 v = glm::lookAt(eye, at, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1), glm::vec3(0));
        const glm::vec3 off = glm::vec3(glm::inverse(v)[0]) * (e ? 0.032f : -0.032f);
        s.eye[e] = eye + off;
        s.viewProj[e] = projectionFromFov(-t, t, halfFov, -halfFov, 0.04f, 160.0f) * v * glm::translate(glm::mat4(1), -off);
    }
}
bool ShotStage::shoot(const SceneFrame& s, const char* path) {
    r.render(0, s);
    vkQueueWaitIdle(vk.queue);
    const RenderStats& st = r.stats();
    LOGI("%s: %u triangles, %u draws, %u chunks", path, st.triangles, st.draws, st.chunks);
    return writePpm(vk, image, ext, path);
}
ShotStage::~ShotStage() {
    if (vk.device) {
        vkDeviceWaitIdle(vk.device);
        r.shutdown();
        if (image) vkDestroyImage(vk.device, image, nullptr);
        if (mem) vkFreeMemory(vk.device, mem, nullptr);
    }
    vk.destroy();
}

void buildMap(Map& m, int zone) { if (zone == 0) facility::build(m); else if (zone == Z_LOBBY) btm::buildLobby(m); else if (zone == Z_SANDBOX) btm::buildSandbox(m); else if (zone == Z_HUB) hub::build(m); else if (zone == Z_MONK) monk::build(m); else if (zone == Z_NEXUS) rift::buildNexus(m); else if (zone == Z_STAGE) rift::buildStage(m); else if (zone == Z_CITY) rift::buildCity(m); else if (zone == Z_ORBIT) rift::buildOrbit(m); else if (zone == Z_HORIZON) rift::buildHorizon(m); else if (worldZone(zone)) rift::buildWorld(m, zone - Z_WORLD0); else btm::buildArena(m, zone - Z_ARENA0); }

int runBake(int argc, char** argv) {   // --bake-light <folder> [zone]
    if (argc < 1) return 1;
    for (int z = 0; z < Z_COUNT; ++z) {
        if (argc > 1 && std::atoi(argv[1]) != z) continue;
        static Map m[Z_COUNT];
        buildMap(m[z], z);
        if (!m[z].bake(std::string(argv[0]) + "/" + m[z].lightFile)) return 1;
    }
    return 0;
}

int runRenderMap(int argc, char** argv) {   // --render-map <zone> then any number of: out.ppm ex ey ez ax ay az
    if (argc < 8) return 1;
    static Map m;
    const int zone = std::atoi(argv[0]);
    buildMap(m, zone);
    LOGI("%s: %zu triangles, %zu vertices, %zu collision triangles, %zu lamps, %zu loot spots, %zu walkable cells", m.name.c_str(), m.triangles(), m.mesh.v.size(), m.b.cidx.size() / 3, m.lamps.size(), m.loot.size(), m.nav.cells());
    if (std::getenv("OODIE_ROOMS")) for (size_t r = 0; r < m.rooms.size(); ++r) {
        int n = 0;
        for (const Lamp& l : m.lamps) n += m.roomAt(l.pos) == (int)r;
        glm::vec3 sum(0);
        const Rect& q = m.rooms[r].r;
        int k = 0;
        for (float x = q.x0 + 1; x < q.x1 - 0.5f; x += 1) for (float z = q.z0 + 1; z < q.z1 - 0.5f; z += 1) { sum += m.lightAt({x, 1.2f, z}); ++k; }
        sum /= (float)k;
        LOGI("  %-18s %2d lamps  light %.2f %.2f %.2f", m.rooms[r].name.c_str(), n, sum.x, sum.y, sum.z);
    }
    ShotStage st(1280, 960);
    if (!st.init() || !st.r.setZones({m.zone()})) return 1;
    for (int i = 1; i + 6 < argc; i += 7) {
        SceneFrame s;
        float v[6];
        for (int k = 0; k < 6; ++k) v[k] = (float)std::atof(argv[i + 1 + k]);
        const glm::vec3 eye(v[0], v[1], v[2]), at(v[3], v[4], v[5]);
        st.camera(s, eye, at, 0.70f);
        s.fog = m.fog;
        s.exposure = m.exposure;
        s.mirror = m.mirror;
        for (Door& d : m.doors) d.open = 1;
        m.visible(eye, s.viewProj, s.roomVisible);
        if (std::getenv("OODIE_CHARS")) {
            const glm::vec3 fwd = glm::normalize(flat(at - eye)), side(-fwd.z, 0, fwd.x);
            for (int k = 0; k < 3; ++k) {
                Gait g;
                const glm::vec3 p = flat(eye) + fwd * 2.2f + side * ((k - 1) * 1.5f);
                const float yaw = yawOf(-fwd), sc = k == 0 ? 1.45f : k == 1 ? 1.35f : 1.0f;
                g.update(0.01f, p, yaw, sc, [](const glm::vec3&) { return 0.0f; });
                RigInput in;
                g.apply(in, p, yaw, glm::normalize(eye - p - glm::vec3(0, 1.2f, 0)), Rig::get(k).eyeHeight(), sc);
                in.jaw = 1;
                RigPose rp;
                Rig::get(k).pose(in, rp);
                CharDraw c;
                c.skin = 0;
                Rig::get(k).skin(rp, c);
                s.chars.push_back(c);
            }
        }
        if (!st.shoot(s, argv[i])) return 1;
    }
    return 0;
}

// Pictures of moments in the game: --render-scene <name> <out.ppm> [<name> <out.ppm> ...]
#include "game_test.h"
int runRenderScene(int argc, char** argv) {
    if (argc < 2) return 1;
    ShotStage st(1280, 960);
    if (!st.init()) return 1;
    static Game loader;
    loader.init({}, 1);
    std::vector<ZoneMesh> zones;
    for (int z = 0; z < Z_COUNT; ++z) zones.push_back(loader.map(z).zone());
    if (!st.r.setZones(zones)) return 1;
    using glm::vec3;
    for (int a = 0; a + 1 < argc; a += 2) {
        const std::string n = argv[a];
        Save sv;
        sv.coins = 340;
        sv.hat = 8;
        sv.hats = 1023;
        sv.furs = 7;
        sv.monsters = 511;
        sv.name = "APE";
        Sim s(31, sv, n.rfind("hub", 0) == 0 || n.rfind("hobs", 0) == 0);
        const auto num = [&](size_t at) { return n.size() > at ? (float)std::atof(n.c_str() + at) : 0.0f; };
        vec3 cam(0), at(0);
        bool third = false;
        auto toMatch = [&](int monster, int map) {
            s.g.travel(Z_LOBBY);
            s.step(120);
            Match& m = s.g.match();
            m.timer = 0.01f;
            s.step(2);
            m.monster = monster;
            m.map = map;
            m.timer = 0.01f;
            for (int i = 0; i < 400 && s.g.zone() != Z_ARENA0 + map; ++i) s.step();
            m.timer = 0.01f;
            s.step(60);
        };
        if (n.rfind("scare", 0) == 0) {   // scare2.6 = that many seconds into it
            s.look = {1, 0, 0};
            s.go({24, 0.5f, 54});
            s.g.husk().walk.pos = {24.6f, 0, 54};
            s.step(2);
            while (s.g.caught() && s.g.husk().scareT < num(5)) s.step();
            s.step(1);
        } else if (n == "hunt") {
            s.look = {1, 0.05f, 0};
            s.go({24, 0.6f, 54});
            Husk& k = s.g.husk();
            k.walk.pos = {34, 0, 54.3f};
            k.walk.yaw = -1.57f;
            k.hear(s.g.map(), s.in.head, 40);
            s.step(110);
        } else if (n == "wardrobe") {
            s.look = {-1, 0.02f, 0};
            s.go({30.2f, 1.1f, 69});
            s.step(30);
        } else if (n == "wardrobe2") { s.look = glm::normalize(vec3(0.45f, 0, 1)); s.go({33, 1.4f, 71.4f}); s.step(5); }
        else if (n == "monsters") { s.look = glm::normalize(vec3(1, 0.02f, -0.3f)); s.go({35, 1.4f, 67}); s.step(5); }
        else if (n == "hats") { s.look = glm::normalize(vec3(0.1f, -0.1f, -1)); s.go({33.5f, 1.5f, 66.6f}); s.step(5); }
        else if (n == "computer") { s.look = {-1, 0.05f, 0}; s.go({31.8f, 1.6f, 81}); s.step(5); }
        else if (n == "depot") { s.look = glm::normalize(vec3(0.15f, 0.0f, -1)); s.go({64.8f, 1.4f, 67.4f}); s.g.pack() = {L_GOLD, L_DIAMOND}; s.step(5); }
        else if (n == "statue") { s.look = glm::normalize(vec3(1, 0.05f, -0.1f)); s.go({68, 1.4f, 81.4f}); s.step(5); }
        else if (n == "loot") {
            s.look = glm::normalize(vec3(0, -0.45f, -1));
            s.go({84, 1.35f, 17.0f});
            for (int i = 0; i < L_COUNT; ++i) { Item it; it.type = i; it.pos = {83.0f + (i % 6) * 0.4f, 0.75f + (i / 6) * 0.45f, 15.8f}; it.seed = 5 + i; s.g.items().list.push_back(it); }
            s.step(5);
        } else if (n.rfind("den", 0) == 0) { s.g.travel(Z_LOBBY); s.step(120); const int i = (int)num(3); s.g.save().monster = i * 3; const vec3 at = s.g.map().marker("beast", i)->pos; s.go({at.x + 0.3f, 1.1f, at.z - 3.6f}); s.look = glm::normalize(vec3(-0.25f, -0.02f, 1)); s.step(5);
        } else if (n.rfind("sand", 0) == 0) { s.g.travel(Z_SANDBOX); s.step(200); s.g.match().dummiesWalk = false; s.go({9, 1.5f, 13}); s.look = glm::normalize(vec3(n == "sandpanel" ? -0.75f : 0.0f, -0.08f, n == "sandpanel" ? -0.35f : -1.0f)); s.step(10);
        } else if (n == "halldoors") { s.g.travel(Z_LOBBY); s.step(120); s.go({11, 1.7f, 6}); s.look = glm::normalize(vec3(0, 0.02f, 1)); s.step(5);
        } else if (n == "lobby") { s.g.travel(Z_LOBBY); s.step(120 + 90 * 14); s.look = glm::normalize(vec3(0.05f, 0.08f, -1)); s.go({10.5f, 1.6f, 12}); s.step(3); }
        else if (n == "home") { s.g.travel(Z_LOBBY); s.step(200); s.look = glm::normalize(vec3(0, 0.02f, 1)); s.go({10.5f, 1.4f, 9.6f}); s.step(3); }
        else if (n.rfind("arena", 0) == 0) { toMatch(2, (int)num(5)); s.step(40); const Ape& b = s.g.match().apes[2]; third = true; at = b.eye - vec3(0, 0.2f, 0); const vec3 f = b.walk.look; cam = b.eye + f * 2.4f + vec3(f.z, 0.15f, -f.x) * 0.7f; }
        else if (n == "badge") { s.g.setHusk(false); s.g.save().early = s.g.save().badge = s.g.save().buddy = s.g.save().buddyOn = 1; s.g.save().hats |= 1u << kEarlyHat; s.g.save().hat = kEarlyHat; const Marker* mr = s.g.map().marker("wardrobe"); s.go({29.5f, 0.9f, 68}); const vec3 mc = s.g.map().mirror.center; s.go({mc.x + 1.6f, 0.95f, mc.z}); s.look = glm::normalize(vec3(-1, -0.1f, 0)); s.step(30); (void)mr; }
        else if (n.rfind("needle", 0) == 0) {   // needle0: a bot's needle monster at rest; needle1: it spears an ape
            toMatch(2, 0);
            Match& m = s.g.match();
            m.beast = MODEL_NEEDLE;
            m.beastSkin = 0;
            const Map& mp = s.g.map();
            const vec3 p = mp.nav.nearest(mp.rooms[0].r.mid());
            s.go(p + vec3(0, 40, 0));
            Ape& mon = m.apes[2];
            mon.walk.pos = p;
            mon.walk.path.clear();
            mon.walk.yaw = 0;
            mon.stun = 0;
            if (num(6) > 0) { Ape& v = m.apes[1]; v.walk.pos = p + vec3(0, 0, 0.8f); v.walk.path.clear(); v.eye = v.walk.pos + vec3(0, 0.95f, 0); s.step((int)(90 * 1.7f)); }
            else { mon.stun = 100; s.step(20); }
            s.go(p + vec3(-2.0f, 1.2f, 1.6f));
            s.look = glm::normalize(p + vec3(0, 0.9f, 0.4f) - s.in.head);
            s.step(1);
        }
        else if (n.rfind("rip", 0) == 0) {   // the player as the monster: rip0..rip2 = arm, head, half
            toMatch(0, 0);
            Match& m = s.g.match();
            const Map& mp = s.g.map();
            const vec3 p = mp.nav.nearest(mp.rooms[0].r.mid() + vec3(4, 0, 4));
            s.look = glm::normalize(vec3(0, -0.12f, -1));
            s.go(p + vec3(0, 1.25f, 0));
            Ape& v = m.apes[1];
            v.walk.pos = p + vec3(0, 0, -0.62f);
            v.walk.path.clear();
            v.walk.yaw = 0;
            v.gait = Gait();
            s.step(2);
            const Rig& rig = Rig::get(MODEL_PLAYER);
            const int kind = (int)num(3);
            s.in.hands[0].pos = rig.point(v.pose, rig.chest());
            s.in.hands[1].pos = kind == 0 ? glm::mix(rig.point(v.pose, rig.hand(0)), rig.wound(v.pose, PART_ARM_L), 0.35f) : kind == 1 ? rig.point(v.pose, rig.head()) + vec3(0, 0.12f, 0) : rig.point(v.pose, rig.hips());
            s.in.hands[0].squeeze = s.in.hands[1].squeeze = 1;
            s.step(2);
            for (int i = 0; i < 40; ++i) { s.in.hands[0].pos += vec3(0, 0.009f, 0); s.in.hands[1].pos += vec3(0, 0.009f, 0); s.step(); }
            const vec3 d = kind == 0 ? vec3(1, 0.1f, 0) : kind == 1 ? vec3(0.1f, 1, 0) : vec3(0, -1, 0);
            const char mode = n.size() > 4 ? n[4] : 'w';   // rip0s = just before it gives, rip0w60 = 60 frames after, rip0b = bitten, rip0f = smashed on the floor
            if (mode == 'b') { s.in.hands[0].pos = s.in.head + vec3(0, -0.42f, -0.24f); s.in.hands[1].squeeze = 0; s.step(12); s.in.hands[1].trigger = 1; s.step(14); }
            else if (mode == 'f') { s.in.hands[1].squeeze = 0; s.in.hands[0].pos += vec3(0, 0.1f, -0.35f); s.step(5); for (int i = 0; i < 20 && v.alive; ++i) { s.in.hands[0].pos.y -= 0.075f; s.step(); } s.in.hands[0].pos = s.in.head + vec3(0.4f, -0.4f, -0.1f); s.look = glm::normalize(vec3(0, -0.75f, -1)); s.step((int)num(5)); }
            else {
                for (int i = 0; i < (mode == 's' ? 27 : 90) && v.parts == PART_ALL; ++i) { s.in.hands[0].pos -= d * 0.005f; s.in.hands[1].pos += d * 0.005f; s.step(); }
                if (mode == 'w' && num(5) > 20) s.look = glm::normalize(vec3(0, -0.5f, -1));
                s.step(mode == 's' ? 1 : 5 + (int)num(5));
            }
        } else if (n.rfind("victim", 0) == 0) {   // victim2.0 = seconds after being caught
            toMatch(2, 1);
            Match& m = s.g.match();
            const vec3 p = s.g.map().nav.nearest(s.g.map().rooms[0].r.mid());
            s.go(p + vec3(0, 0.45f, 0));
            m.apes[2].walk.pos = p + vec3(0, 0, -0.8f);
            for (int i = 0; i < (int)(num(6) * 90); ++i) s.step();
        } else if (n.rfind("corpse", 0) == 0) {   // corpse12 = the dead ape no. 12, seen from the side it faces
            const auto& all = s.g.ambient().bodies();
            LOGI("%zu bodies", all.size());
            const auto& q = all[(size_t)num(6) % all.size()];
            const vec3 f = glm::normalize(flat(vec3(q.pose.world[Rig::get(MODEL_PLAYER).chest()][2])) + vec3(1e-3f, 0, 0));
            const vec3 c = q.pos - vec3(0, 0.2f, 0);
            for (float a : {0.5f, -0.6f, 1.4f, -1.5f, 2.4f, 3.1f}) { const vec3 d(f.x * std::cos(a) - f.z * std::sin(a), 0, f.x * std::sin(a) + f.z * std::cos(a)); s.look = glm::normalize(-d * 1.6f - vec3(0, 0.65f, 0)); s.go(c + d * 1.6f + vec3(0, 0.65f, 0)); if (!s.g.map().bakeWorld.blocked(s.in.head, c)) break; }
            s.step(3);
        } else if (n == "own") {   // back at the place where the Husk killed the player
            s.g.pack() = {L_GOLD, L_DIAMOND, L_RUBY};
            s.look = {1, 0, 0};
            s.go({24, 0.5f, 54});
            s.g.husk().walk.pos = {24.6f, 0, 54};
            s.step(2);
            const vec3 w = [&] { while (s.g.caught()) { if (s.g.husk().scareT > 6) break; s.step(); } return s.g.husk().wallPoint + s.g.husk().wallNormal * 2.6f; }();
            const vec3 b = s.g.husk().wallPoint;
            for (int i = 0; i < 400; ++i) s.step();
            s.g.setHusk(false);
            s.go({w.x, 1.2f, w.z});
            s.look = glm::normalize(vec3(b.x, 0.5f, b.z) - s.in.head);
            s.step(3);
        } else if (n == "nest") { s.g.setHusk(false); const Marker* k = s.g.map().marker("heart"); s.go(k->pos + vec3(1.1f, 0.55f, 1.3f)); s.look = glm::normalize(k->pos - s.in.head); s.step(10); }
        else if (n == "contracts") { const Marker* k = s.g.map().marker("contracts"); s.go(k->pos + vec3(2.2f, 0, 0)); s.look = {-1, 0, 0}; s.step(5); }
        else if (n == "sellboard") { const Marker* k = s.g.map().marker("sellboard"); s.go(k->pos + vec3(0, 0, 2.6f)); s.look = {0, 0, -1}; s.step(5); }
        else if (n == "watcher") { s.g.husk().walk.pos = {104, 0, 40}; s.go({30, 0.35f, 54}); s.look = {1, 0, 0}; s.step(100); if (!s.g.fright().summon(s.g.map(0), s.in.head, s.look)) LOGE("nowhere"); else s.look = glm::normalize(s.g.fright().watcherPos() + vec3(0, 1.0f, 0) - s.in.head); s.step(5); }
        else if (n == "page") { s.g.setHusk(false); const vec3 p = s.g.noteAt(3); s.go({p.x, 0.5f, p.z + 0.6f}); s.in.hands[1].pos = p + vec3(0, 0.05f, 0); s.step(3); s.in.hands[1].squeeze = 1; s.step(3); s.in.hands[1].pos = s.in.head + vec3(0.3f, -0.3f, -0.2f); s.look = glm::normalize(vec3(0, -0.15f, -1)); s.step(30); }
        else if (n == "glow") { s.g.setHusk(false); s.go({47.5f, 0.5f, 53.4f}); s.step(200); for (Item& it : s.g.items().list) if (it.type == L_GLOW) it.spent = true; std::vector<GameEvent> e; s.g.fright().startBlackout(e); s.look = glm::normalize(vec3(0, -0.3f, 1)); s.step(150); }
        else if (n == "buddy" || n == "buddyback") { s.g.setHusk(false); s.g.save().buddy = s.g.save().buddyOn = 1; s.go({33, 0.5f, 71}); s.g.pet().pos = {33.0f, 0.12f, 71.75f}; s.g.pet().vel = vec3(0); s.g.pet().yaw = n == "buddy" ? 3.14159f : 0.0f; s.look = glm::normalize(vec3(0, -0.45f, 1)); s.step(2); }
        else if (n == "plushshop") { s.go({29.3f, 0.9f, 72.8f}); s.look = glm::normalize(vec3(-0.05f, 0.08f, 1)); s.step(60); }
        else if (n == "title") { s.step(500); }
        else if (n == "night") { s.g.setHusk(false); s.look = {1, 0, 0}; s.go({52, 0.7f, 54}); s.step(130); }
        else if (n.rfind("stalk", 0) == 0) {   // stalk3 = that many metres away
            s.g.save().best = 2; s.g.setNight(2); s.g.husk().walk.pos = {104, 0, 40}; s.look = {1, 0, 0}; s.go({30, 0.7f, 54}); s.step(700);
            s.g.stalker().place(s.g.map(0), {30 + num(5), 0, 54.2f}, s.in.head); s.look = glm::normalize(vec3(30 + num(5), 1.0f, 54.2f) - s.in.head); s.step(3);
        } else if (n.rfind("bite", 0) == 0) {   // bite1.0 = seconds into the Plush's kill
            std::vector<GameEvent> e; s.g.save().best = 2; s.g.setNight(2); s.look = {1, 0, 0}; s.go({30, 0.7f, 54}); s.step(20);
            s.g.stalker().startScare(s.g.map(0), s.in.head, s.look, e); while (s.g.stalker().scare && s.g.stalker().scareT < num(4)) s.step();
        } else if (n == "board" || n == "board3") { s.g.setHusk(false); const Marker* k = s.g.map(0).marker("power"); s.go(k->pos + vec3(0.5f, 0.9f, 1.9f)); s.look = glm::normalize(k->pos + vec3(0, 0.75f, 0) - s.in.head); s.step(560); }
        else if (n == "fuse") { s.g.setHusk(false); vec3 p(0); for (const Item& it : s.g.items().list) if (it.type == L_FUSE) p = it.pos; s.go(p + vec3(0.8f, 0.7f, 1.9f)); s.look = glm::normalize(p - s.in.head); s.step(560); }
        else if (n == "escape") { s.g.setHusk(false); s.look = {-1, 0, 0}; s.go({64, 0.7f, 54}); s.step(20); s.g.forceEscape(); s.step(60); }
        else if (n.rfind("closing", 0) == 0) { s.g.husk().walk.pos = {104, 0, 40}; s.look = {1, 0, 0}; s.go({30, 0.7f, 54}); s.step(600); std::vector<GameEvent> e; s.g.fright().startClosing(s.in.head, e); s.step((int)(90 * num(7))); }
        else if (n == "behind") { s.g.husk().walk.pos = {104, 0, 40}; s.look = {1, 0, 0}; s.go({30, 0.7f, 54}); s.step(600); s.g.fright().sneak(s.g.map(0), s.in.head, s.look); s.step(2); s.look = {-1, 0.12f, 0}; s.step(3); }
        else if (n == "words") { s.g.husk().walk.pos = {104, 0, 40}; s.look = {1, 0, 0}; s.go({30, 0.7f, 54}); s.step(600); s.g.fright().write(s.g.map(0), s.in.head, s.look); s.look = glm::normalize(s.g.fright().writingAt() - s.in.head); s.step(3); }
        else if (n == "mission") { const Marker* k = s.g.map(0).marker("mission"); s.go(k->pos + vec3(std::sin(k->yaw), 0.1f, std::cos(k->yaw)) * 1.9f); s.look = glm::normalize(k->pos - s.in.head); s.step(5); }
        else if (n == "gear") { const Marker* k = s.g.map(0).marker("gear"); s.go(k->pos + vec3(1.9f, 0, 0)); s.look = {-1, 0, 0}; s.step(300); }
        else if (n == "wrist") { s.g.save().gear = 7; s.g.save().charms = 2; s.g.husk().walk.pos = {39, 0, 54}; s.look = glm::normalize(vec3(1, -0.55f, 0)); s.go({30, 0.7f, 54}); s.step(560); s.g.husk().walk.pos = {36, 0, 54}; const vec3 side = glm::normalize(glm::cross(s.look, vec3(0, 1, 0))); s.in.hands[0].pos = s.in.head + s.look * 0.33f + side * 0.02f;
            float best = -9; glm::quat q(1, 0, 0, 0);   // the back of the hand towards the eyes, fingers up
            for (int i = 0; i < 12; ++i) for (int j = 0; j < 12; ++j) for (int k = 0; k < 12; ++k) { const glm::quat r = glm::angleAxis(i * 0.5236f, vec3(0, 1, 0)) * glm::angleAxis(j * 0.5236f, vec3(1, 0, 0)) * glm::angleAxis(k * 0.5236f, vec3(0, 0, 1)); const glm::mat3 h = basisFromGrip(r, 0); const float v = glm::dot(h[1], -s.look) + 0.6f * glm::dot(h[2], side) + 0.4f * h[2].y; if (v > best) { best = v; q = r; } }
            s.in.hands[0].rot = q; s.step(150); }
        else if (n == "mask") { s.g.setHusk(false); s.g.save().best = 6; s.g.save().hats |= 1u << kMaskHat; s.g.save().hat = kMaskHat; const vec3 mc = s.g.map().mirror.center; s.go({mc.x + 1.0f, 0.95f, mc.z}); s.look = glm::normalize(vec3(-1, -0.05f, 0)); s.step(1400); }
        else if (n.rfind("hub", 0) == 0) { const vec3 d[4] = {{0, 0.14f, -1}, {-1, 0.14f, -0.15f}, {1, 0.05f, -0.1f}, {0.15f, 0.2f, 1}}; s.look = glm::normalize(d[std::min(3, std::max(0, (int)num(3) - 1))]); s.step(300); }
        else if (n.rfind("hobs", 0) == 0) {   // hobsboot, hobsgames, hobsgame, hobsavatar, hobswatch
            s.look = glm::normalize(vec3(0, 0, -1)); s.step(60);
            const vec3 side(1, 0, 0);
            const vec3 want = glm::normalize(vec3(0, -0.45f, -1));
            s.in.hands[0].pos = s.in.head + want * 0.34f;
            float best = -9; glm::quat q(1, 0, 0, 0);   // the back of the hand towards the eyes
            for (int i = 0; i < 12; ++i) for (int j = 0; j < 12; ++j) for (int k = 0; k < 12; ++k) { const glm::quat r = glm::angleAxis(i * 0.5236f, vec3(0, 1, 0)) * glm::angleAxis(j * 0.5236f, vec3(1, 0, 0)) * glm::angleAxis(k * 0.5236f, vec3(0, 0, 1)); const glm::mat3 h = basisFromGrip(r, 0); const float v = glm::dot(h[1], -want) + 0.6f * glm::dot(h[2], side) + 0.4f * h[2].y; if (v > best) { best = v; q = r; } }
            s.in.hands[0].rot = q; s.look = want; s.step(5); s.in.hands[0].pos += s.in.head + want * 0.34f - s.g.watchPos(); s.step(5);
            if (n != "hobswatch") s.look = glm::normalize(vec3(0, 0, -1));
            if (n != "hobswatch") {
                s.tapWatch(); s.step(n == "hobsboot" ? 130 : 90 * 4);
                if (n == "hobsgame") s.press(0.65f, 0.12f);
                if (n == "hobsmonk") s.press(0.48f, -0.24f);
                if (n == "hobsavatar") s.press(-0.20f, 0.34f);
                s.in.hands[0].pos = s.in.head + vec3(-0.3f, -0.3f, -0.3f); s.in.hands[1].pos = s.in.head + vec3(0.3f, -0.3f, -0.3f); s.in.hands[1].rot = glm::quat(1, 0, 0, 0); s.step(3);
            }
        }
        else if (n.rfind("monk", 0) == 0) {   // Monk Games: monk, monkgate, monkball, monkcrowd, monkdesk, monktop, monkside, monkback, monkkeeper, monkdark, monkfight, monkthumb
            s.g.save().monkNo = n == "monkdesk" ? 0 : 217;
            s.g.travel(Z_MONK);
            s.step(90 * 2);
            monk::Hall& q = s.g.hall();
            const vec3 mid(monk::kMid, 0, 0);
            auto view = [&](const vec3& from, const vec3& to) { s.go(from); s.look = glm::normalize(to - from); s.step(3); };
            auto stand = [&](int i, const vec3& p, float yaw) { q.apes[i].pos = q.apes[i].walk.pos = p; q.apes[i].yaw = q.apes[i].walk.yaw = yaw; q.apes[i].walk.path.clear(); q.apes[i].walk.wp = 0; q.apes[i].wait = 99; q.apes[i].gait.init = false; };
            s.step(90 * 7);
            if (n == "monkgate") view(mid + vec3(1.5f, 1.2f, 17), mid + vec3(0, 4.2f, 5));
            else if (n == "monkball") view(mid + vec3(3, 1.0f, 33), monk::kBall);
            else if (n == "monkcrowd" || n == "monkfight") {
                for (int i = 0; i < 5; ++i) stand(i, mid + vec3(-1.9f + i * 0.95f, 0, 30.4f - 0.6f * (i % 2)), i == 1 ? 3.0f : 0.25f - 0.1f * i);
                stand(9 + 8 - 1 + 1, mid + vec3(2.9f, 0, 28.0f), -0.3f);
                s.step(80); if (n == "monkfight") { for (int i = 0; i < 2; ++i) { q.pillows[i].pos = q.apes[i * 2].eye + vec3(0, 0.1f, 0.9f); q.pillows[i].vel = {0, 0.5f, -7}; q.pillows[i].by = -2; } s.step(16); }
                view(mid + vec3(0, 0.75f, 32.9f), mid + vec3(0, 0.55f, 30));
            }
            else if (n == "monkkeeper") { stand(18, mid + vec3(-0.7f, 0, 31), 0.2f); stand(19, mid + vec3(0.7f, 0, 31), 2.6f); s.step(80); view(mid + vec3(0, 0.8f, 33), mid + vec3(0, 0.75f, 31)); }
            else if (n == "monkdesk") view(s.g.map().marker("desk")->pos + vec3(1.2f, 0.75f, 2.3f), s.g.map().marker("desk")->pos + vec3(0, 0.2f, 0));
            else if (n == "monktop") view({3.0f, 7.5f, 25.5f}, {24, 3.5f, 12});
            else if (n == "monkbed") view({6.0f, 5.6f, 22.0f}, {4.4f, 4.6f, 19});
            else if (n == "monkback") view(mid + vec3(0, 1.4f, 27), mid + vec3(0, 5, 50));
            else if (n == "monkside") view(mid + vec3(4, 1.2f, 30), {4, 3.5f, 18});
            else if (n == "monkstair") view({12.6f, 0.9f, 20.5f}, {4, 3.2f, 18});
            else if (n == "monkdoor") view(mid + vec3(7.2f, 0.9f, 10), mid + vec3(8.6f, 1.2f, 6));
            else if (n == "monkdark") { q.dark = 20; s.step(200); view(mid + vec3(3.5f, 1.4f, 38), mid + vec3(-1, 4.2f, 15)); }
            else if (n == "monkthumb") { s.go({2.0f, 7.5f, 45}); s.step(3); third = true; cam = mid + vec3(6.0f, 6.2f, 40); at = mid + vec3(-1.4f, 4.6f, 10); }
            else view(s.in.head, s.in.head + vec3(0, 0.27f, -1));
        }
        else if (n.rfind("rift", 0) == 0) {   // riftlobby, riftportal, riftclose, riftwear, riftsiegegate, riftabove, riftstage, riftpads, riftend, riftopen
            Save& v = s.g.save();
            v.coins = 640; v.cape = 1; v.capes = 7; v.paint = 0; v.incursions = 12; v.incSaved = 5; v.name = "OODIE";
            const bool stage = n == "riftstage" || n == "riftpads" || n == "riftend" || n == "riftopen";
            s.g.travel(stage ? Z_STAGE : Z_NEXUS);
            s.step(90 * 9);
            auto view = [&](const vec3& p, const vec3& to) { s.go(p); s.look = glm::normalize(to - p); s.step(2); };
            const Map& m = s.g.map();
            const vec3 c(rift::kDeckMid, 0, rift::kDeckMid);
            if (n == "riftlobby") view(c + vec3(0, 0.95f, 8.2f), c + vec3(0, 2.0f, -12));
            else if (n == "riftportal") view(m.marker("incursion")->pos + vec3(1.6f, 0.9f, 6.2f), m.marker("incursion")->pos + vec3(0, 2.3f, 0));
            else if (n == "riftclose") view(m.marker("incursion")->pos + vec3(-2.6f, 0.7f, 3.4f), m.marker("incursion")->pos + vec3(1.0f, 1.4f, 0));
            else if (n == "riftsiegegate") view(m.marker("laststand")->pos + vec3(6.2f, 1.0f, 2.6f), m.marker("laststand")->pos + vec3(0, 2.1f, 0));
            else if (n == "riftarchive") view(m.marker("archive")->pos + vec3(3.2f, 0.9f, -2.8f), m.marker("archive")->pos + vec3(0, 1.4f, 0));
            else if (n == "riftsand") view(m.marker("sandbox")->pos + vec3(-5.2f, 0.9f, -4.4f), m.marker("sandbox")->pos + vec3(0, 2.0f, 0));
            else if (n == "riftwear") view(rift::kWardrobeAt + vec3(-6.6f, 1.3f, 0), rift::kWardrobeAt + vec3(1, 0.75f, 0));
            else if (n == "riftshop") view(rift::kWardrobeAt + vec3(-3.0f, 1.1f, -2.4f), m.marker("shopA")->pos);
            else if (n == "riftshopb") view(rift::kWardrobeAt + vec3(-3.0f, 1.1f, 2.4f), m.marker("shopB")->pos);
            else if (n == "riftrobot") { s.g.rift().nexus.bots.resize(1); s.step(200); view(rift::kWardrobeAt + vec3(0.2f, 1.1f, 3.9f), m.marker("paint", 5)->pos + vec3(0.6f, 0.7f, 0)); }
            else if (n == "riftabove") { s.step(2); third = true; cam = c + vec3(-16, 15, 34); at = c + vec3(9, -2, 0); }
            else if (n == "riftwell") view(c + vec3(2.6f, 1.0f, 4.2f), c + vec3(0, 1.5f, 0));
            else {
                rift::Stage& q = s.g.rift().stage;
                q.ending = 1; q.shown = 0;
                s.step(90 * 14);
                if (n == "riftend") q.left = 0.3f;
                if (n == "riftopen") q.left = -1.0f;
                if (n == "riftend") { view(c + vec3(0, 0.95f, 6), c + vec3(0, 4.9f, -12)); s.step(80); }
                else if (n == "riftopen") { q.chosen = 1; view(c + vec3(1.5f, 0.95f, 6.5f), c + vec3(0, 2.6f, -4)); s.step(170); }
                else if (n == "riftpads") view(c + vec3(-3.2f, 1.0f, -2.2f), c + vec3(0.5f, 1.3f, -8));
                else view(c + vec3(0, 0.95f, 5.0f), c + vec3(0, 3.8f, -12));
            }
        }
        else if (n.rfind("war", 0) == 0) {   // war0..3, warclose, warshop, warsilo, wargun, warfly, warbeam, warpush, warfoe, warwin, warlose, warsaved, warthumb
            Save& v = s.g.save();
            v.suit = 0;
            rift::War& w = s.g.rift().war;
            const int home = n == "war1" || n == "warlose" ? 1 : n == "war2" || n == "warbeam" ? 2 : n == "war3" ? 3 : 0;
            w.begin(0, home, n == "warclose" || n == "warpush" ? 3 : home == 1 ? 2 : home == 2 ? 1 : home == 3 ? 0 : n == "warthumb" ? 1 : 0);
            s.g.travel(Z_WORLD0 + home);
            s.step(90 * 2);
            auto view = [&](const vec3& p, const vec3& to) { s.go(p); s.look = glm::normalize(to - p); s.step(2); };
            const Map& m = s.g.map();
            const vec3 c(rift::kBaseMid, 0, rift::kBaseMid);
            view(c + vec3(0, 0.9f, 12.5f), c + vec3(0, 7.6f, -10));
            const float at = n == "warhole" ? 3.0f : n == "warcoming" ? 6.0f : n == "warcoming2" ? 7.6f : n == "warshut" ? 11.0f : 0;   // the opening
            if (at > 0) s.step((int)(90 * (at - w.t)));
            else { s.step(90 * 11); w.side[1].nextShot = 1; w.side[0].purse = 200; s.step(90 * 6); }
            auto airborne = [&](const vec3& p) { w.becomeHero0(); w.fly.on = true; w.fly.t = 0; s.in.head = p; s.restHands(); s.look = glm::normalize(w.foePos() - p); s.step(3); };
            if (n == "warclose") { w.gap = 34; w.side[1].hp = 60; s.step(60); }
            else if (n == "warshop") view(m.marker("shop")->pos + vec3(2.1f, -0.25f, 0.3f), m.marker("shop")->pos + vec3(0, 0, -0.3f));
            else if (n == "warsilo") view(m.marker("silopanel", 1)->pos + vec3(1.2f, -0.3f, 3.4f), m.marker("silopanel", 1)->pos + vec3(0, 1.1f, -3));
            else if (n == "wargun") { view(m.marker("turret", 0)->pos + vec3(0.3f, -0.1f, 1.3f), m.marker("turret", 0)->pos + vec3(0, 1.6f, -4)); }
            else if (n == "warcity") view(m.marker("spawn")->pos + vec3(0, 0.6f, 0), c + vec3(0, 5.5f, 0));   // where you arrive
            else if (n == "warstreet") view(c + vec3(-10.6f, 0.6f, 47), c + vec3(-10.8f, 2.6f, 20));
            else if (n == "warroof" || n == "wargrab") { const rift::War::Gun& g = w.guns[n == "wargrab" ? 1 : 0]; const vec3 p = g.pos, out = glm::normalize(flat(c - p)); view(p + out * -1.7f + vec3(0.2f, 0.35f, 0), p + out * 6.0f + vec3(0, 1.0f, 0)); if (n == "wargrab") { s.in.hands[1].pos = p; s.in.hands[1].squeeze = 1; s.step(3, false); s.in.hands[1].squeeze = 0; s.in.hands[1].pos = s.in.head + s.look * 0.45f + vec3(0.16f, -0.16f, 0); s.look = glm::normalize(w.foePos() - s.in.head); s.in.hands[1].pos = s.in.head + s.look * 0.5f + vec3(0.18f, -0.18f, 0); for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(0.95f, vec3(1, 0, 0)); w.energy = 90; w.silo[0] = 0; s.in.hands[1].trigger = 1; s.step(3); } }
            else if (n == "warpad") view(m.marker("pad", 0)->pos + vec3(1.6f, 0.7f, 2.4f), m.marker("padto", 0)->pos);
            else if (n == "warabove") { airborne(c + vec3(6, 30, 62)); s.look = glm::normalize(vec3(-0.1f, -0.55f, -0.8f)); s.step(3); }
            else if (n == "warmissiles") { w.side[1].purse = 900; w.side[0].purse = 900; w.gap = 95; s.step(90 * 7); }
            else if (n == "warcrash" || n == "warcrash2") { w.gap = 0.05f; s.step(n == "warcrash" ? 150 : 330); }
            else if (n == "warbutton") { w.energy = 1500; view(rift::War::buttonAt() + vec3(0.6f, 0.45f, 1.7f), rift::War::buttonAt() + vec3(0, 0.4f, 0)); }
            else if (n == "warbomb" || n == "warheld") { w.energy = 1500; view(rift::War::buttonAt() + vec3(0.5f, 0.45f, 1.3f), rift::War::buttonAt() + vec3(0, 0.35f, 0)); s.in.hands[1].pos = rift::War::buttonAt(); s.step(5, false); s.in.hands[1].pos = s.in.head + s.look * 0.4f + vec3(0.3f, -0.2f, 0); s.step(90 * 2);
                if (n == "warheld") { w.becomeHero0(rift::War::POLARITY); s.step(3); s.in.hands[1].pos = w.bomb.pos; s.in.hands[1].squeeze = 1; s.step(3, false); s.look = glm::normalize(w.foePos() - s.in.head); s.in.hands[1].pos = s.in.head + s.look * 0.6f + vec3(0.1f, -0.15f, 0); s.step(3, false); } }
            else if (n == "warpolar") { w.becomeHero0(rift::War::POLARITY); w.fly.on = true; w.fly.t = 0; w.energy = 400; s.in.head = c + vec3(0, 14, 16); s.restHands(); w.side[1].nextShot = 0; w.side[1].purse = 900; s.step(90 * 5); for (const auto& r : w.rockets) if (r.team == 1) { s.look = glm::normalize(r.pos - s.in.head); break; } s.in.hands[1].pos = s.in.head + s.look * 0.5f + vec3(0.2f, -0.2f, 0); const vec3 a = glm::normalize(vec3(0, -0.35f, -1)), ax = glm::cross(a, s.look); s.in.hands[1].rot = glm::angleAxis(std::acos(glm::clamp(glm::dot(a, s.look), -1.0f, 1.0f)), glm::normalize(ax)); s.step(2, false); }
            else if (n == "warshop2") { v.coins = 3200; const Marker& k = *m.marker("shop"); const vec3 nn(std::sin(k.yaw), 0, std::cos(k.yaw)); view(k.pos + nn * 4.6f + vec3(0, 0.2f, 0), k.pos + vec3(0, -0.2f, 0)); }
            else if (n == "warground") view(c + vec3(5, 0.9f, 9), c + vec3(-9, 0.8f, 0));
            else if (n == "warsouth") view(c + vec3(3, 0.9f, 2), c + vec3(-2, 3.5f, 22));
            else if (n == "warfly" || n == "warbeam" || n == "warpush" || n == "warfoe") {
                airborne(c + vec3(2, 34, -8));
                if (n == "warfly") { s.look = glm::normalize(vec3(-0.1f, -0.75f, -0.8f)); s.step(3); }
                if (n == "warbeam") { s.in.hands[1].trigger = 1; for (int h = 0; h < 2; ++h) s.in.hands[h].rot = glm::angleAxis(0.95f, vec3(1, 0, 0)); s.step(40); }
                if (n == "warpush") { w.gap = 60; for (int h = 0; h < 2; ++h) { s.in.hands[h].squeeze = 1; s.in.hands[h].rot = glm::angleAxis(0.95f, vec3(1, 0, 0)); s.in.hands[h].pos = s.in.head + vec3(h ? 0.25f : -0.25f, 0.05f, -0.45f); } s.step(60, false); }
                if (n == "warfoe") { w.side[1].nextHero = 0; s.step(90 * 4); for (auto& h : w.heroes) h.pos = s.in.head + glm::normalize(w.foePos() - s.in.head) * 9.0f + vec3(2.5f, 0, 0); s.step(20); }
            }
            else if (n == "warwin") { w.side[1].hp = 0.01f; w.hurt0(1); s.step(110); }
            else if (n == "warlose") { w.side[0].hp = 0.01f; w.hurt0(0); s.step(150); }
            else if (n == "warsaved") { w.gap = 201; s.step(100); }
            else if (n == "warthumb") { w.gap = 60; w.side[1].hp = 55; airborne(c + vec3(0, 26, 0)); w.heroes.clear(); rift::War::Champion h; h.team = 0; h.suit = 0; for (bool& q : w.told) q = true; s.step(90 * 4); h.pos = s.in.head + vec3(-1.5f, -0.5f, -3.4f); h.goal = h.pos; h.vel = {0, 3, -9}; h.think = 9; h.t = 3.4f; h.aimAt = w.foePos(); w.heroes.push_back(h); s.step(6); w.hero = false; }
        }
        else if (n.rfind("orbit", 0) == 0) {   // the sandbox: orbit, orbitcome, orbitnear, orbitcrash0..9 (seconds since they touched), orbitme, orbitme2, orbitwar, orbitfly
            s.g.travel(Z_ORBIT);
            s.step(90 * 2);
            rift::Orbit& q = s.g.rift().orbit;
            const vec3 c(rift::Orbit::kMid, 0, rift::Orbit::kMid);
            auto view = [&](const vec3& p, const vec3& to) { s.go(p); s.look = glm::normalize(to - p); s.step(2); };
            view(c + vec3(0.5f, 0.9f, 1.5f), q.mid() - vec3(0, 8, 0));
            rift::Ctx x;
            std::vector<GameEvent> ev;
            Rng rng(5);
            x.ev = &ev;
            x.rng = &rng;
            if (n == "orbitpads") { s.g.save().regent = 1; view(c + vec3(-0.5f, 1.3f, -1.0f), c + vec3(5.6f, 0.8f, -2.2f)); }
            else if (n == "orbitforge" || n == "orbitforge2") { q.hero = 2; q.startForge(x); s.step(90 * 8, false); if (n == "orbitforge2") for (int k = 0; k < 5; ++k) { q.plates[k].home = true; } view(c + vec3(0, 1.4f, -6), rift::Orbit::coreAt()); s.step(90 * 2, false); }
            else if (n == "orbitgold") { q.hero = 2; q.startForge(x); for (auto& p : q.plates) p.home = true; s.step(90 * 4, false); for (int i = 0; i < 26; ++i) q.gold[i] = 1; s.go(rift::Orbit::newWorld() + vec3(0, 2.2f, 8.5f)); s.look = glm::normalize(vec3(0, -0.28f, -1)); s.restHands(); s.in.hands[1].pos = s.in.head + vec3(0.25f, -0.35f, -0.6f); s.in.hands[1].trigger = 1; s.step(8, false); }
            else if (n == "orbitgift") { s.g.save().regent = s.g.save().battleHat = s.g.save().regentShirt = s.g.save().ironMask = 1; s.g.travel(Z_NEXUS); s.step(90 * 2); const Marker& k = *s.g.map().marker("you"); const float yw = k.yaw + 0.45f * 4.3f; const vec3 f(std::sin(yw), 0, std::cos(yw)); view(k.pos + f * 1.9f + vec3(0, 1.25f, 0), k.pos + vec3(0, 0.95f, 0)); }
            else if (n == "orbitcome") { q.pick[1] = 2; q.spawn(x); s.step(190); }
            else if (n == "orbitnear") { q.gap = 9; q.rate = 3; s.step(30); }
            else if (n.rfind("orbitcrash", 0) == 0) { if (n.size() > 10) { q.gap = 0.1f; q.rate = 9; s.step(90 * (n[10] - '0') + 45); } }
            else if (n == "orbitme" || n == "orbitme2") { q.w[0].on = q.w[1].on = false; q.sendOne(x); s.step(90 * 7); for (int i = 0; i < 900 && (n == "orbitme" ? glm::length(q.w[2].pos - c) > 95 : q.w[2].age < 1.8f); ++i) s.step(1); s.look = glm::normalize(q.w[2].pos - s.in.head); s.step(1); }
            else if (n == "orbitwar") { q.missiles = q.heroes = q.meteors = true; q.pick[0] = 3; q.w[0].look = 3; s.step(90 * 6); }
            else if (n == "orbitdeck") view(c + vec3(2.2f, 1.0f, 5.4f), c + vec3(-2.6f, 1.4f, -4));
        }
        else if (n.rfind("hor", 0) == 0) {   // horstart, horpanel, horback, and in the run: horcity, horroof, horjump, hortear, horfire, horthin, horice, horarch, horgate, horstone, horcaught, horwon, horabove, horthumb
            using H = rift::Horizon;
            s.g.save().paint = 2;
            s.g.travel(Z_HORIZON);
            s.step(90 * 6);
            H& q = s.g.rift().horizon;
            const auto& v = H::course();
            auto view = [&](const vec3& p, const vec3& to) { s.go(p); s.look = glm::normalize(to - p); };
            if (n == "horstart") { view(s.in.head, v[0].out() + vec3(0, 1.6f, 0)); s.step(3); }
            else if (n == "horpanel") { const vec3 k = s.g.map().marker("console")->pos; view(k + vec3(1.7f, -0.1f, 1.3f), k); s.step(3); }
            else if (n == "horback") { view(v[0].c + vec3(0, 0.9f, -3), q.holeAt()); s.step(3); }
            else {
                auto runTo = [&](int slab, float along, float behind, bool back, float look = 0.9f) {   // on that piece, the hole `behind` metres away
                    rift::Ctx c;
                    s.g.travel(Z_HORIZON);
                    s.step(90 * 3);
                    const vec3 p = v[slab].c + v[slab].ahead() * (v[slab].hz * along) + vec3(0, 0.95f, 0);
                    q.level = 1;
                    s.go(v[0].out() + v[0].ahead() * -1.0f + vec3(0, 0.9f, 0));
                    s.step(3);
                    s.go(v[1].c + vec3(0, 0.9f, 0));
                    s.step(3);
                    for (size_t i = 0; i < q.runners.size(); ++i) { q.runners[i].s = H::track()[slab * 2].s + 3.0f + i * 2.6f; q.runners[i].trip = 99; }
                    q.front = p.z + behind;
                    q.stoneT = 99;
                    q.biome = H::biomeOf(slab);
                    for (int i = 0; i < 90 * 7; ++i) { q.front = v[0].c.z + 30; q.stoneT = 99; s.step(1); }   // the words go away
                    q.front = p.z + behind;
                    for (size_t i = 0; i < q.runners.size(); ++i) q.runners[i].s = H::track()[slab * 2].s + 3.0f + i * 2.6f;
                    s.go(p);
                    s.look = back ? glm::normalize(q.holeAt() - p) : glm::normalize(v[std::min<size_t>(slab + 2, v.size() - 1)].c + vec3(0, look, 0) - p);
                    s.step(1);
                };
                if (n == "horcity") { runTo(1, -0.7f, 30, false); s.step(120); }
                else if (n == "horroof") { runTo(5, -0.6f, 26, false); s.step(60); }
                else if (n == "horjump") { runTo(4, 0.2f, 26, false, 2.0f); s.step(50); }
                else if (n == "hortear") { runTo(6, 0.3f, 20, true); s.step(110); }
                else if (n == "horfire") { runTo(12, -0.8f, 30, false); s.step(60); }
                else if (n == "horthin") { runTo(18, -0.8f, 24, false); s.step(60); }
                else if (n == "horstone") { runTo(25, -0.7f, 24, false); q.stoneT = 0; s.step(110); }
                else if (n == "horice") { runTo(27, -0.9f, 30, false); s.step(60); }
                else if (n == "horarch") { runTo(34, -1.1f, 24, false); s.step(60); }
                else if (n == "horgate") { runTo(36, -0.8f, 24, false, 2.2f); s.step(60); }
                else if (n == "hornear") { runTo(20, 0.0f, 6, true); s.step(40); }
                else if (n == "horcaught") { runTo(21, 0.0f, 0.2f, true); s.step(120); }
                else if (n == "horwon") { runTo(36, 0.0f, 24, true); s.go(s.g.map().marker("gate")->pos + vec3(0, 1.8f, 0)); s.step(2); s.look = glm::normalize(q.holeAt() - s.in.head); s.step(150); }
                else if (n == "horabove") { runTo(8, 0, 14, false); s.step(50); third = true; cam = v[8].c + vec3(28, 26, 6); at = v[12].c + vec3(0, 0, 14); }
                else if (n == "horthumb") { runTo(5, 0.5f, 13, false); for (size_t i = 0; i < q.runners.size(); ++i) q.runners[i].s = H::track()[10].s + 4.0f + i * 1.7f; s.step(70); third = true; for (auto& a : q.bots) a.name = " "; cam = v[6].c + v[6].ahead() * 0.4f + vec3(1.5f, 1.25f, 0); at = q.holeAt() - vec3(1, 4.5f, 0); }
            }
        }
        else if (n.rfind("siege", 0) == 0) {   // siege, siegewave, siegeboss, siegefist, siegesnap, siegethumb, siegewon
            s.g.travel(Z_CITY);
            s.step(90 * 2);
            rift::Siege& q = s.g.rift().siege;
            auto view = [&](const vec3& p, const vec3& to) { s.go(p); s.look = glm::normalize(to - p); s.step(2); };
            const vec3 c(32, 0, 32);
            view(c + vec3(1.5f, 0.95f, 10), c + vec3(0, 5.6f, -12));
            if (n == "siegewave" || n == "siegethumb") {
                q.wave = 3; q.shards = 3; q.state = rift::Siege::WAVE; q.toSpawn = 22;
                s.step(90 * 7);
                q.foes.clear();
                q.dropped = false;
                q.spawned = 0;
                q.spawnT = 0;
                for (int k = 0; k < 15; ++k) { rift::Siege::Foe f; f.seed = k * 1.7f; f.fire = 3; q.foes.push_back(f); }
                int i = 0;
                for (auto& f : q.foes) { f.kind = i % 5 == 0 ? rift::Siege::BRUTE : i % 2 ? rift::Siege::HUNTER : rift::Siege::DRONE; f.hp = f.maxHp = 30; f.pos = c + vec3(((i * 7) % 5 - 2) * 2.7f + (i / 5) * 0.8f, 1.9f + (i % 3) * 1.25f, 5.0f - (i / 5) * 2.6f); f.goal = f.pos; f.think = 9; ++i; }
                s.in.hands[1].trigger = 1;
                s.step(14);
            } else if (n == "siegeboss") { q.wave = 5; q.shards = 5; q.state = rift::Siege::REST; q.stateT = 6.9f; s.step(90 * 4); if (!q.foes.empty()) { q.foes[0].pos = c + vec3(0, 4.4f, -2); q.foes[0].goal = q.foes[0].pos; } s.step(30); }
            else if (n == "siegefist" || n == "siegesnap" || n == "siegewon") {
                q.shards = 5; q.dropped = true; q.drop = s.in.head; q.state = rift::Siege::BOSS;
                s.step(5);
                int i = 0;
                for (auto& f : q.foes) { f.pos = c + vec3((i % 5 - 2) * 2.4f, 2.2f + (i % 3) * 1.4f, 1 - (i / 4) * 2.4f); f.goal = f.pos; f.think = 20; ++i; }
                for (int h = 0; h < 2; ++h) { s.in.hands[h].squeeze = 1; s.in.hands[h].pos = s.in.head + vec3(h ? 0.24f : -0.24f, -0.10f, -0.5f); }
                s.step(n == "siegefist" ? 100 : 118, false);
                s.step(n == "siegesnap" ? 210 : n == "siegewon" ? 90 * 9 : 0, false);
            }
        }
        else if (n.rfind("at:", 0) == 0) { float v[6] = {}; std::sscanf(n.c_str() + 3, "%f,%f,%f,%f,%f,%f", v, v + 1, v + 2, v + 3, v + 4, v + 5); s.g.setHusk(false); s.go({v[0], v[1], v[2]}); s.look = glm::normalize(vec3(v[3], v[4], v[5]) - s.in.head); s.step(200); }
        else { LOGE("no scene called %s", n.c_str()); return 1; }
        SceneFrame f;
        if (!third) { cam = s.in.head; at = cam + s.look; }
        st.camera(f, cam, at, 0.70f);
        MeshData dyn;
        {   // what a frame costs the processor
            const auto t0 = std::chrono::steady_clock::now();
            for (int i = 0; i < 20; ++i) { SceneFrame q; st.camera(q, cam, at, 0.70f); s.g.picture(q, dyn); }
            const auto t1 = std::chrono::steady_clock::now();
            LOGI("%s: picture %.2f ms dynamic", n.c_str(), std::chrono::duration<double, std::milli>(t1 - t0).count() / 20);
        }
        s.g.picture(f, dyn);
        LOGI("%s: %zu dynamic vertices, %zu characters", n.c_str(), dyn.v.size(), f.chars.size());
        st.r.updateDynamic(std::move(dyn));
        if (!st.shoot(f, argv[a + 1])) return 1;
    }
    return 0;
}

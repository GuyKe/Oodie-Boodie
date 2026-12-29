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

void buildMap(Map& m, int zone) { if (zone == 0) facility::build(m); else if (zone == Z_LOBBY) btm::buildLobby(m); else if (zone == Z_SANDBOX) btm::buildSandbox(m); else if (zone == Z_HUB) hub::build(m); else if (zone == Z_PLANETS) planets::build(m); else if (zone == Z_TOWER) arcade::Tower::build(m); else if (zone == Z_HEIST) arcade::Heist::build(m); else if (zone == Z_JUNGLE) arcade::Jungle::build(m); else if (zone == Z_BANDIT) arcade::Bandit::build(m); else if (zone == Z_SCRIBBLE) arcade::Scribble::build(m); else if (zone == Z_BONGO) arcade::Bongo::build(m); else if (zone == Z_CANOPY) arcade::Canopy::build(m); else if (zone >= Z_MORE0 && zone < Z_COUNT) arcade::kMoreGame[zone - Z_MORE0].build(m); else btm::buildArena(m, zone - Z_ARENA0); }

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
                if (n == "hobsgame") s.press(-0.47f, 0.095f);
                if (n == "hobspage2" || n == "hobspage3") { s.press(1.08f, -0.295f); s.step(30); }
                if (n == "hobspage3") { s.press(1.08f, -0.295f); s.step(30); }
                if (n == "hobsmore") { s.press(1.08f, -0.295f); s.step(30); s.press(-0.94f, 0.095f); s.step(30); }
                if (n == "hobsavatar") s.press(-0.20f, 0.34f);
                s.in.hands[0].pos = s.in.head + vec3(-0.3f, -0.3f, -0.3f); s.in.hands[1].pos = s.in.head + vec3(0.3f, -0.3f, -0.3f); s.in.hands[1].rot = glm::quat(1, 0, 0, 0); s.step(3);
            }
        }
        else if (n.rfind("pc", 0) == 0) {   // Planets Collide: pchome, pcboard, pcheroes, pcfly, pcpush, pcsky, pcthumb
            s.g.save().pcDone = 3;
            s.g.travel(Z_PLANETS);
            s.step(90 * 6);
            const vec3 home(planets::kSize / 2, 0, planets::kSize / 2);
            auto lookAt = [&](const vec3& p) { s.look = glm::normalize(p - s.in.head); };
            auto put = [&](const vec3& p) { s.g.pc().flying = true; s.in.head = p; s.in.hands[0].pos = p + vec3(-0.25f, -0.3f, -0.35f); s.in.hands[1].pos = p + vec3(0.25f, -0.3f, -0.35f); };
            if (n == "pchome") { s.look = glm::normalize(vec3(0.05f, 0.05f, -1)); s.step(10); }
            else if (n == "pcboard") { s.in.head = home + vec3(0, 0.85f, -4.2f); s.restHands(); lookAt(s.g.map().marker("missions")->pos); s.step(10); }
            else if (n == "pcheroes") { s.look = glm::normalize(vec3(0, 0.05f, 1)); s.step(10); }
            else {
                const int k = n == "pcfly" || n == "pcthumb" || n == "pcearth" ? 1 : n == "pcsky" ? 4 : n == "pcmoon" ? 0 : n == "pcice" ? 2 : n == "pcdark" ? 5 : 3;
                s.g.planetsStart(k);
                Game::Pc& p = s.g.pc();
                const vec3 mid = (p.pair.b[0].pos + p.pair.b[1].pos) * 0.5f, dir = glm::normalize(mid - home);
                const float R = p.pair.b[0].r;
                if (n == "pcfly") { put(mid - dir * 150.0f); p.vel = dir * 40.0f; }
                else if (n == "pcsky") put(mid - dir * 260.0f);
                else if (n == "pcearth" || n == "pcmoon" || n == "pcice" || n == "pclava" || n == "pcdark") put(p.pair.b[0].pos - dir * (R * 2.3f));
                else if (n == "pcwalk") { const vec3 q = p.pair.b[0].pos; put(q - dir * (R + 2.2f)); }
                else if (n == "pcthumb") {   // nearly touching, seen close
                    for (int i = 0; i < 2; ++i) p.pair.b[i].pos = mid + (p.pair.b[i].pos - mid) * (1.12f * R / glm::length(p.pair.b[i].pos - mid));
                    put(mid - dir * 62.0f);
                }
                else { const vec3 q = p.pair.b[0].pos; put(q - dir * (R + 1.5f)); }
                p.wait = 0;
                if (n == "pcpush") {
                    for (int i = 0; i < 90 * 6; ++i) {
                        const vec3 c = p.pair.b[0].pos, in = glm::normalize(c - s.in.head), side = glm::normalize(glm::cross(in, vec3(0, 1, 0))), up = glm::cross(side, in);
                        put(c - in * (R + 1.0f));
                        s.look = glm::normalize(in * 0.62f + up * 0.78f);
                        for (int h = 0; h < 2; ++h) { s.in.hands[h].squeeze = i > 90 * 5.5f ? 1.0f : 0.0f; s.in.hands[h].pos = s.in.head + in * 0.62f + up * 0.12f + side * (h ? 0.22f : -0.22f); s.in.hands[h].rot = glm::quat_cast(glm::mat3(lookRot(-in))); }
                        s.step(1);
                    }
                } else if (n == "pcwalk") {
                    const vec3 c = p.pair.b[0].pos, in = glm::normalize(c - s.in.head), side = glm::normalize(glm::cross(in, vec3(0, 1, 0))), up = glm::cross(side, in);
                    s.look = glm::normalize(in * 0.45f + up * 0.89f); s.in.hands[0].pos = s.in.hands[1].pos = s.in.head - vec3(0, 3, 0); s.step(90 * 6);
                } else for (int i = 0; i < 4; ++i) { lookAt(n == "pcearth" || n == "pcmoon" || n == "pcice" || n == "pclava" || n == "pcdark" ? p.pair.b[0].pos : mid); s.step(n.size() > 4 && i == 3 ? 90 * 6 : 2); }
                if (n == "pcthumb") { p.state = Game::Pc::WON; p.broken = -1; p.vel = vec3(0); for (auto& q : p.pair.b) q.vel = vec3(0); s.step(90 * 10); p.bare = true; put(s.in.head); lookAt(mid); s.in.hands[0].pos = s.in.hands[1].pos = s.in.head - vec3(0, 3, 0); s.step(2); }
            }
        }
        else if (n.rfind("tower", 0) == 0 || n.rfind("heist", 0) == 0 || n.rfind("jungle", 0) == 0 || n.rfind("bandit", 0) == 0) {   // the monkey games: name, name2, name3, namethumb
            const int z = n[0] == 't' ? Z_TOWER : n[0] == 'h' ? Z_HEIST : n[0] == 'j' ? Z_JUNGLE : Z_BANDIT;
            s.g.travel(z);
            s.step(90 * 7);
            auto view = [&](const vec3& head, const vec3& at) { s.in.head = head; s.look = glm::normalize(at - head); s.in.hands[0].pos = head + vec3(-0.3f, -0.45f, -0.1f); s.in.hands[1].pos = head + vec3(0.3f, -0.45f, -0.1f); };
            const bool thumb = n.find("thumb") != std::string::npos, two = n.back() == '2', three = n.back() == '3';
            if (z == Z_TOWER) {
                const arcade::Tower::Step q = arcade::Tower::step(12);
                if (thumb) { view({24.5f, 9.0f, 27.0f}, {15, 11.0f, 15}); }
                else if (two) view(q.top + vec3(0, 0.7f, 0), arcade::Tower::step(15).top);
                else if (three) { const vec3 g = arcade::Tower::goal(); view(g + vec3(2.4f, 0.4f, 2.0f), g); }
                else view({15, 0.6f, 23.5f}, {15, 4.5f, 17});
            } else if (z == Z_HEIST) {
                s.step(90 * 30);
                if (thumb) view({18.5f, 3.2f, 21.0f}, {14, 0.6f, 14});
                else if (two) view(arcade::Heist::base(0) + vec3(0, 1.0f, 1.0f), arcade::Heist::base(0) + vec3(0, 0.5f, -3));
                else if (three) view({13, 1.0f, 17.6f}, {14.5f, 0.6f, 15});
                else view({15, 0.6f, 24.5f}, {15, 0.7f, 15});
            } else if (z == Z_JUNGLE) {
                arcade::Jungle& j = s.g.jungle();
                if (two || thumb || three) { j.state = 1; j.left = 40; j.away = 0; j.beast.pos = {22.0f - (thumb ? 0.6f : 3.0f), 0, 22.0f - 6.5f}; j.fuel = 45; }
                s.step(3);
                if (thumb) { j.beast.pos = {22.6f, 0, 16.2f}; j.beast.yaw = 0; j.beast.look = {0, 0, 1}; view({22.4f, 1.0f, 23.6f}, {22.3f, 1.0f, 17}); s.step(2); }
                else if (two) view({22, 0.6f, 27}, {20, 1.0f, 17});
                else if (three) view(j.babies[0].pos + vec3(2.0f, 0.8f, -1.6f), j.babies[0].pos + vec3(0, 0.4f, 0));
                else view({22, 0.6f, 26.5f}, {22, 0.8f, 20});
            } else {
                s.step(90 * 3);
                if (thumb) { arcade::Bandit& q = s.g.bandit(); for (int i = 1; i < 4; ++i) q.who[i].body.place({12.3f + i * 0.9f, 0, 11.4f + (i == 2 ? 0.5f : 0.0f)}, 0.0f, i % 3, i); q.who[2].body.reach = true; q.who[2].body.reachAt = vec3(14.1f, 1.0f, 12.6f); q.who[2].role = arcade::Bandit::BANDIT; view({14.1f, 1.1f, 14.6f}, {14.1f, 0.75f, 11.6f}); s.step(1); }
                else if (two) view({19.5f, 4.5f, 19.5f}, {12, 0.3f, 12});
                else view({14, 0.6f, 17.4f}, {14, 0.7f, 10});
            }
            s.step(thumb ? 0 : 3);
        }
        else if (n.rfind("scribble", 0) == 0 || n.rfind("bongo", 0) == 0 || n.rfind("canopy", 0) == 0) {
            const int z = n[0] == 's' ? Z_SCRIBBLE : n[0] == 'b' ? Z_BONGO : Z_CANOPY;
            s.g.save().bongoBeat = 1;
            s.g.travel(z);
            s.step(90 * 3);
            auto view = [&](const vec3& head, const vec3& at) { s.in.head = head; s.look = glm::normalize(at - head); s.in.hands[0].pos = head + vec3(-0.3f, -0.45f, -0.1f); s.in.hands[1].pos = head + vec3(0.3f, -0.45f, -0.1f); };
            const bool thumb = n.find("thumb") != std::string::npos, two = n.back() == '2', three = n.back() == '3';
            if (z == Z_SCRIBBLE) {
                arcade::Scribble& q = s.g.scribble();
                s.step(90 * 6);
                auto ring = [&](float x, float y, float rx, float ry, float a0, float a1, int ink) { q.ink = ink; glm::vec2 last(x + std::cos(a0) * rx, y + std::sin(a0) * ry); for (int i = 1; i <= 40; ++i) { const float a = a0 + (a1 - a0) * i / 40; const glm::vec2 p(x + std::cos(a) * rx, y + std::sin(a) * ry); q.line(last, p); last = p; } };
                ring(0, -0.05f, 0.30f, 0.34f, 0, 6.3f, 4);
                for (int i = 0; i < 9; ++i) ring(0, -0.05f, 0.27f - i * 0.03f, 0.31f - i * 0.034f, 0, 6.3f, i % 3 == 2 ? 4 : 1);
                ring(0, -0.12f, 0.17f, 0.12f, 3.2f, 6.2f, 0); ring(0, -0.12f, 0.17f, 0.02f, 0, 3.2f, 0);
                for (int i = 0; i < 5; ++i) { const float x = -0.14f + i * 0.07f; q.line({x - 0.03f, -0.10f}, {x, -0.17f}); q.line({x, -0.17f}, {x + 0.03f, -0.10f}); }
                for (int e = -1; e <= 1; e += 2) { q.ink = 0; q.line({e * 0.14f, 0.24f}, {e * 0.24f, 0.46f}); q.line({e * 0.24f, 0.46f}, {e * 0.27f, 0.20f}); q.line({e * 0.28f, 0.0f}, {e * 0.46f, 0.12f}); q.line({e * 0.46f, 0.12f}, {e * 0.52f, 0.02f}); }
                q.ink = 1;
                if (n == "scribble") { s.in.head += vec3(0, 0.25f, 0.15f); s.look = {0, 0, -1}; s.step(2); s.in.hands[0].pos = s.in.head + vec3(-0.35f, -0.5f, -0.1f); s.in.hands[1].pos = s.in.head + vec3(0.25f, -0.25f, -0.4f); s.step(5); }
                else {
                    arcade::Ctx k; std::vector<GameEvent> ev; Rng rr(4); Save sv; k.ev = &ev; k.rng = &rr; k.save = &sv;
                    q.finishDrawing(k);
                    if (three) { s.step(90 * 1); s.in.head += vec3(0.25f, 0.3f, 0.6f); s.look = glm::normalize(vec3(-0.1f, 0.1f, -1)); s.step(60); }
                    else {
                        s.step(90 * 4); q.stun = 99; s.step(90 * 4);
                        const vec3 eye = arcade::Scribble::cell(7, 0) + vec3(0.1f, thumb ? 0.55f : 0.75f, 0.2f);
                        view(eye, eye + vec3(-0.05f, thumb ? 0.18f : 0.05f, 1));
                        q.rubber[0].pos = arcade::Scribble::cell(7, 1) + vec3(thumb ? 0.55f : 0.6f, 0.55f, 0.3f); q.rubber[0].state = 0;
                        q.beast.pos = arcade::Scribble::cell(7, two ? 2 : 1) + vec3(0, 0, thumb ? 0.2f : 0.9f); q.beast.path.clear(); q.stun = two ? 2 : 0;
                        s.step(two ? 2 : 4);
                    }
                }
            } else if (z == Z_BONGO) {
                arcade::Bongo& q = s.g.bongo();
                s.in.head.y = 0.85f; s.restHands(); s.look = glm::normalize(vec3(0, 0.12f, -1)); s.step(90 * 5);
                if (n != "bongo") {
                    arcade::Ctx k; std::vector<GameEvent> ev; Rng rr(4); Save sv; k.ev = &ev; k.rng = &rr; k.save = &sv;
                    q.start(k, thumb ? 1 : 0);
                    q.health = 0.6f;
                    q.combo = 14;
                    for (auto& w : q.notes) if (w.phrase < 3) w.state = 1;
                    const float at = 7 * 8 * 60.0f / (thumb ? 116 : 96) + 0.55f;
                    q.clock = at; q.segment = 8; q.theirNext = 7 * 16; for (auto& w : q.notes) if (w.at < at) w.state = 1;
                    if (thumb) { s.in.head = {13, 1.5f, 16.6f}; s.look = glm::normalize(vec3(0, 0.08f, -1)); s.in.hands[0].pos = s.in.hands[1].pos = s.in.head - vec3(0, 3, 0); s.step(2); q.kit = {13, 0.95f, 15.2f}; s.step(1); }
                    else { s.in.hands[0].pos = q.drum(0) + vec3(0, 0.12f, 0.1f); s.in.hands[1].pos = q.drum(2) + vec3(0, 0.12f, 0.1f); s.step(20); }
                }
            } else {
                arcade::Canopy& q = s.g.canopy();
                if (n != "canopy") {
                    q.money = 640; q.wave = 6; q.state = arcade::Canopy::WAVE; q.queue = {0, 1, 2};
                    const vec3 at[8] = {{9.0f, 0, 3.3f}, {7.3f, 0, 3.4f}, {5.4f, 0, 3.3f}, {3.4f, 0, 1.3f}, {10.6f, 0, 4.6f}, {3.4f, 0, 7.6f}, {8.2f, 0, 1.4f}, {10.6f, 0, 7.4f}};
                    for (int i = 0; i < 8; ++i) q.towers.push_back({i % 4, 1 + (i % 3), at[i], 0, 0, 0});
                    for (int i = 0; i < 13; ++i) q.bugs.push_back({i == 6 ? 4 : i % 4, 300, 330, 3.0f + i * 0.95f, 0, 0, 100 + i});
                    s.step(40);
                }
                if (thumb) { view({4.2f, 0.95f, 4.55f}, {9.5f, 0.25f, 2.3f}); q.money = 640; }
                else if (two) view({7.2f, 1.0f, 5.9f}, {7.4f, 0.35f, 2.4f});
                else if (three) view({7.2f, 3.6f, 13.2f}, {7.0f, 0, 6.0f});
                else view({7.25f, 0.75f, 9.0f}, {7.1f, 0.7f, 6});
            }
            s.step(thumb ? 0 : 1);
        }
        else if (n.rfind("more", 0) == 0) {   // more<game>_<scene>; scene 9 is the picture for the menu
            int k = 0, which = 0;
            if (std::sscanf(n.c_str(), "more%d_%d", &k, &which) < 1 || k < 0 || k >= arcade::kMore) { LOGE("no scene called %s", n.c_str()); return 1; }
            s.g.travel(Z_MORE0 + k);
            if (std::sscanf(n.c_str(), "more%*d_%d", &which) == 1 && which == 9) s.step(90 * 11); else s.step(90 * 2);   // the title has gone by then
            arcade::Ctx c;
            std::vector<GameEvent> ev;
            Rng rng(5);
            c.ev = &ev; c.rng = &rng; c.save = &s.g.save(); c.head = s.in.head; c.time = 3;
            for (int h = 0; h < 2; ++h) c.hands[h] = s.in.hands[h];
            vec3 head = s.in.head, at = head + s.look;
            const glm::quat was = c.look;
            s.g.more(k).shot(c, s.g.map(), which, head, at);
            (void)was;
            s.in.head = head;
            s.look = glm::normalize(at - head);
            for (int h = 0; h < 2; ++h) { s.in.hands[h] = c.hands[h]; s.in.hands[h].vel = vec3(0); if (which == 9) s.in.hands[h].pos = head - vec3(0, 3, 0); }
            s.step(1);
            s.in.head = head;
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

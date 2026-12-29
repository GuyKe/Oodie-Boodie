// What the monkey games share: their monkeys, signs, bananas and painted daylight.
#include <algorithm>
#include <cmath>

#include "audio/audio.h"
#include "game/arcade.h"
#include "game/things.h"

using glm::vec3;
static const vec3 Y(0, 1, 0);

namespace arcade {
void Monkey::place(const vec3& p, float yaw, int f, int h) {
    walk = Walker();
    walk.pos = vec3(p.x, 0, p.z);
    walk.yaw = yaw;
    walk.look = {std::sin(yaw), 0, std::cos(yaw)};
    gait = Gait();
    fur = f;
    hat = h;
    reach = false;
    update(0.02f, 0);
}
void Monkey::update(float dt, float speed, std::vector<GameEvent>* ev) {
    walk.step(dt, speed, 7);
    vec3 look = walk.look;
    if (walk.done()) { const float w = walk.yaw + 0.7f * std::sin(gait.t * 0.6f + fur * 2 + hat); look = {std::sin(w), 0.05f * std::sin(gait.t + hat), std::cos(w)}; }
    gait.update(std::max(dt, 1e-4f), walk.pos, walk.yaw, 1, [](const vec3&) { return 0.0f; });
    if (ev && gait.stepped && ((int)(gait.t * 7) & 1)) sfx(*ev, SND_SLAP, gait.stepPos, 0.15f, 1.1f);
    const Rig& rig = Rig::get(MODEL_PLAYER);
    RigInput in;
    gait.apply(in, walk.pos, walk.yaw, look, rig.eyeHeight(), 1);
    if (reach) in.hand[1] = reachAt;
    eye = in.eye;
    rig.pose(in, pose);
}
void Monkey::draw(SceneFrame& s, Builder& b, const Map& m, float t, const vec3& viewer) const {
    if (glm::length(viewer - walk.pos) > 45) return;
    CharDraw c;
    const Rig& rig = Rig::get(MODEL_PLAYER);
    rig.skin(pose, c, PART_ALL);
    c.skin = fur;
    c.glow = 2.4f;
    c.tint = vec3(2.0f);
    c.room = m.roomAt({walk.pos.x, 0.5f, walk.pos.z});
    c.radius = 2.2f;
    s.chars.push_back(c);
    if (hat) { auto q = b.with(rig.hatFrame(pose)); drawHat(b, hat, t); }
}

vec3 ape(SceneFrame& s, Builder& b, const Map& m, float t, const ApeLook& q) {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    RigInput in;
    const float k = q.scale;
    in.scale = k;
    in.yaw = q.yaw;
    const vec3 fw = dirOf(q.yaw), lf = glm::cross(Y, fw), look = dirOf(q.yaw + q.turn);
    in.eye = q.pos + Y * (rig.eyeHeight() * k * 0.86f + q.bob) + fw * (0.16f * k);
    in.headRot = lookRot(look);
    for (int h = 0; h < 2; ++h) {
        const vec3 rest = q.pos + lf * ((h ? -0.32f : 0.32f) * k) + fw * (0.38f * k) + Y * (0.10f * k);
        in.hand[h] = q.arm[h] ? q.hand[h] : rest;
        const vec3 reach = in.hand[h] - (q.pos + Y * (0.6f * k));
        in.handBasis[h] = basisFT(q.arm[h] && glm::length(reach) > 0.01f ? glm::normalize(reach) : fw, lf * (h ? 1.0f : -1.0f), h);
    }
    RigPose p;
    rig.pose(in, p);
    CharDraw d;
    rig.skin(p, d, PART_ALL);
    d.skin = q.fur;
    d.tint = q.tint;
    d.glow = 1.5f;
    d.room = m.roomAt({q.pos.x, 0.5f, q.pos.z});
    d.radius = 2.2f * k;
    s.chars.push_back(d);
    if (q.hat) { auto f = b.with(rig.hatFrame(p)); drawHat(b, q.hat, t); }
    return rig.headTop(p);
}
void daylight(SceneFrame& s, const vec3& mid, const vec3& col, float power) {
    DynLight& l = s.lights[2];
    l.pos = mid + vec3(5, 14, 7);
    l.dir = -Y;
    l.cosHalf = -1;
    l.radius = 60;
    l.color = col;
    l.intensity = power;
}
void sign(Builder& b, const vec3& viewer, const vec3& at, const std::string& s, float height, const vec3& col, float glow) {
    vec3 to = viewer - at;
    to.y = 0;
    to = glm::length(to) > 0.01f ? glm::normalize(to) : vec3(0, 0, 1);
    b.text(s, at, vec3(to.z, 0, -to.x), Y, height, col, glow);
}
void banana(Builder& b, const vec3& at, float size, const vec3& col, float glow, float yaw) {
    const vec3 f(std::sin(yaw), 0, std::cos(yaw));
    std::vector<vec3> path;
    for (int i = 0; i <= 5; ++i) {
        const float a = -1.0f + i * 0.4f;
        path.push_back(at + (f * std::sin(a) + Y * (1 - std::cos(a))) * (size * 0.6f));
    }
    b.tube(path, size * 0.13f, 6, Mat(M_PLAIN, col, 0, 1, glow));
    b.sphere(path.front(), vec3(size * 0.09f), Mat(M_PLAIN, {0.35f, 0.25f, 0.05f}, 0, 1, glow), 4, 6);
    b.sphere(path.back(), vec3(size * 0.09f), Mat(M_PLAIN, {0.35f, 0.25f, 0.05f}, 0, 1, glow), 4, 6);
}
void block(Builder& b, const vec3& c, const vec3& h, const vec3& col, uint8_t layer, float scale, bool solid) {
    auto face = [&](const vec3& o, const vec3& u, const vec3& v, float k) { b.quad(o - u - v, o + u - v, o + u + v, o - u + v, Mat(layer, col * k, 0, scale, 2.6f)); };
    const vec3 x(h.x, 0, 0), y(0, h.y, 0), z(0, 0, h.z);
    face(c + y, x, -z, 1.0f);
    face(c - y, x, z, 0.72f);
    face(c + x, -z, y, 0.86f);
    face(c - x, z, y, 0.70f);
    face(c + z, x, y, 0.78f);
    face(c - z, -x, y, 0.66f);
    if (solid) b.cbox(c, h);
}
void ground(Builder& b, float x0, float z0, float x1, float z1, const vec3& col, uint8_t layer, float scale) {
    b.worldUv = true;
    b.quad({x0, 0.012f, z1}, {x1, 0.012f, z1}, {x1, 0.012f, z0}, {x0, 0.012f, z0}, Mat(layer, col, 0, scale, 2.2f));
    b.worldUv = false;
}
void sky(Builder& b, const vec3& eye, const vec3& top, const vec3& horizon, const vec3& low, float starry) {
    MeshData& mesh = b.mesh();
    const uint32_t base = (uint32_t)mesh.v.size();
    const int la = 12, lo = 24;
    for (int i = 0; i <= la; ++i)
        for (int j = 0; j <= lo; ++j) {
            const float a = 3.14159265f * i / la, o = 6.2831853f * j / lo;
            const vec3 n(std::sin(a) * std::cos(o), std::cos(a), std::sin(a) * std::sin(o));
            const vec3 col = n.y > 0 ? glm::mix(horizon, top, std::sqrt(n.y)) : glm::mix(horizon, low, std::min(1.0f, -n.y * 4));
            Vertex v{};
            v.pos = eye + n * 150.0f;
            v.n[1] = 127;
            v.uv = {0.5f, 0.5f};
            for (int k = 0; k < 3; ++k) v.color[k] = (uint8_t)std::clamp(col[k] * 0.5f * 255.0f, 0.0f, 255.0f);
            v.color[3] = 255;
            v.mat[0] = M_PLAIN;
            v.mat[1] = 64;
            mesh.v.push_back(v);
        }
    for (int i = 0; i < la; ++i)
        for (int j = 0; j < lo; ++j) {
            const uint32_t q = base + i * (lo + 1) + j;
            for (const uint32_t k : {q, q + lo + 2, q + 1, q, q + lo + 1, q + lo + 2}) mesh.solid.push_back(k);
        }
    if (starry > 0) {
        Rng st(31);
        for (int i = 0; i < 200; ++i) {
            vec3 n = st.unit();
            n.y = std::fabs(n.y) * 0.9f + 0.1f;
            const float size = st.range(0.12f, 0.4f), bright = st.range(1.2f, 3.5f);
            b.box(eye + glm::normalize(n) * 147.0f, vec3(size * 0.5f), Glow(vec3(0.9f, 0.93f, 1.0f), bright * starry), 0);
        }
    }
}
void boundary(Builder& b, float x0, float z0, float x1, float z1, float h) {
    const float cx = (x0 + x1) / 2, cz = (z0 + z1) / 2, wx = (x1 - x0) / 2, wz = (z1 - z0) / 2;
    b.cbox({cx, h / 2, z0 - 0.3f}, {wx + 0.6f, h / 2, 0.3f});
    b.cbox({cx, h / 2, z1 + 0.3f}, {wx + 0.6f, h / 2, 0.3f});
    b.cbox({x0 - 0.3f, h / 2, cz}, {0.3f, h / 2, wz + 0.6f});
    b.cbox({x1 + 0.3f, h / 2, cz}, {0.3f, h / 2, wz + 0.6f});
}
void palm(Builder& b, const vec3& at, float height, float lean, uint32_t seed) {
    Rng g(seed);
    const float a = g.range(0, 6.28f);
    const vec3 to(std::cos(a) * lean, 0, std::sin(a) * lean);
    std::vector<vec3> trunk;
    for (int i = 0; i <= 5; ++i) trunk.push_back(at + Y * (height * i / 5.0f) + to * ((i / 5.0f) * (i / 5.0f)));
    b.tube(trunk, height * 0.035f + 0.05f, 7, Mat(M_WOOD, {0.55f, 0.40f, 0.24f}, 0, 1, 1.0f));
    const vec3 crown = trunk.back();
    for (int k = 0; k < 7; ++k) {
        const float o = k * 0.9f + g.range(-0.2f, 0.2f), len = height * g.range(0.34f, 0.48f);
        const vec3 d(std::cos(o), 0, std::sin(o)), side(-d.z, 0, d.x);
        const vec3 mid = crown + d * (len * 0.55f) + Y * (len * 0.18f), tip = crown + d * len - Y * (len * 0.22f);
        const Mat leaf(M_PLAIN, vec3(0.10f, 0.40f, 0.14f) * g.range(0.8f, 1.3f), 0, 1, 1.35f);
        const vec3 w = side * (len * 0.16f);
        b.quad(crown, mid - w, mid, crown, leaf);
        b.quad(crown, mid, mid + w, crown, leaf.dim(0.75f));
        b.quad(mid - w, tip, tip, mid, leaf);
        b.quad(mid, tip, tip, mid + w, leaf.dim(0.75f));
        b.quad(mid - w, mid, crown, crown, leaf.dim(0.6f));
        b.quad(mid, mid + w, crown, crown, leaf.dim(0.5f));
    }
    for (int k = 0; k < 3; ++k) b.sphere(crown + vec3(std::cos(k * 2.1f) * 0.18f, -0.16f, std::sin(k * 2.1f) * 0.18f), vec3(0.14f), Mat(M_PLAIN, {0.35f, 0.22f, 0.10f}, 0, 1, 1.3f), 5, 7);
}
}  // namespace arcade

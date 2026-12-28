#include "game/ambient.h"

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/husk.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

// kinds: 0 slumped against a wall, 1 face down, 2 hanging from a hook by the back, 3 only the top half, on its back
static Ambient::Body corpse(int kind, const vec3& p, float yaw, Rng& r) {
    const Rig& rig = Rig::get(MODEL_PLAYER);
    Ambient::Body b;
    b.kind = kind;
    b.skin = r.i(3);
    b.parts = kind == 3 ? PART_ALL & ~PART_LOWER : kind == 1 ? PART_ALL & ~(r.chance(0.5f) ? PART_HEAD : PART_ARM_R) : kind == 2 ? PART_ALL & ~(r.chance(0.6f) ? PART_LOWER : PART_ARM_L) : r.chance(0.6f) ? PART_ALL & ~PART_ARM_L : (int)PART_ALL;
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), l(std::cos(yaw), 0, -std::sin(yaw));
    RigInput in;
    in.yaw = yaw;
    in.lean = kind == 0 ? 0.05f : kind == 2 ? 0.25f : 1.45f;
    in.eye = p + (kind == 0 ? f * 0.12f + Y * 0.64f : kind == 2 ? Y * 1.55f + f * 0.1f : Y * 0.22f + f * 0.25f);
    in.headRot = lookRot(kind == 0 ? f * 0.6f - Y * 0.8f + l * 0.35f : kind == 2 ? f * 0.35f - Y : f - Y * 0.25f + l * 0.4f);
    for (int h = 0; h < 2; ++h) {
        const float s = h ? -1.0f : 1.0f;
        const vec3 sh = in.eye - Y * 0.24f + l * (s * 0.16f);
        in.hand[h] = kind == 2 ? sh - Y * 0.58f + f * 0.05f : kind == 0 ? vec3(p.x, 0.05f, p.z) + l * (s * r.range(0.32f, 0.48f)) + f * r.range(0.12f, 0.38f) : vec3(p.x, 0.05f, p.z) + l * (s * r.range(0.35f, 0.5f)) + f * r.range(-0.1f, 0.65f);
        in.handBasis[h] = basisFT(kind == 2 ? -Y + f * 0.2f : f + l * (s * 0.4f), kind == 2 ? f : -l * s, h);
        in.curl[h] = r.range(0.25f, 0.6f);
    }
    rig.pose(in, b.pose);
    rig.droop(b.pose, kind == 0 ? glm::normalize(-Y + l * 0.6f) : -Y, 0.5f);
    b.pos = in.eye;
    b.wound = in.eye - Y * 0.2f;
    for (int part : {PART_LOWER, PART_ARM_R, PART_ARM_L, PART_HEAD}) if (!(b.parts & part)) b.wound = rig.wound(b.pose, part);
    return b;
}

void Ambient::build(const Map& m, uint32_t seed) {
    *this = Ambient();
    r_ = Rng(seed);
    for (int id = 0; id < (int)m.rooms.size(); ++id) {
        const Room& R = m.rooms[id];
        if (R.safe) continue;
        const float area = R.r.w() * R.r.d();
        auto spot = [&] { return vec3{r_.range(R.r.x0 + 0.8f, R.r.x1 - 0.8f), 0.0f, r_.range(R.r.z0 + 0.8f, R.r.z1 - 0.8f)}; };
        for (int i = 0; i < std::clamp((int)(area / 45), 1, 5); ++i) {
            const vec3 p = spot();
            CastHit up, dn;
            const bool a = m.bakeWorld.raycast(p + Y * (R.h * 0.5f), Y, R.h, up), b = m.bakeWorld.raycast(p + Y * (R.h * 0.5f), -Y, R.h, dn);
            drips_.push_back({vec3(p.x, a ? up.point.y - 0.05f : R.h - 0.1f, p.z), b ? dn.point.y : 0.0f, r_.range(1.6f, 5.5f), r_.range(0, 4), id});
        }
        if (R.s.ceiling == CEIL_PIPES || R.s.ceiling == CEIL_TRUSS) for (int i = 0; i < std::clamp((int)(area / 90), 1, 3); ++i) {
            const bool lx = r_.chance(0.5f), lo = r_.chance(0.5f);
            const vec3 p = lx ? vec3{r_.range(R.r.x0 + 1, R.r.x1 - 1), r_.range(0.4f, R.h - 1.2f), lo ? R.r.z0 + kWall + 0.05f : R.r.z1 - kWall - 0.05f} : vec3{lo ? R.r.x0 + kWall + 0.05f : R.r.x1 - kWall - 0.05f, r_.range(0.4f, R.h - 1.2f), r_.range(R.r.z0 + 1, R.r.z1 - 1)};
            steam_.push_back({p, glm::normalize((lx ? Z : X) * (lo ? 1.0f : -1.0f) + Y * 0.45f), id, r_.range(0, 9)});
        }
        for (int i = 0; i < std::clamp((int)(area / 120), 0, 2); ++i) { Rat q; q.walk.pos = m.nav.random(r_, id); q.wait = r_.range(1, 9); q.run = 0; q.phase = r_.range(0, 9); q.room = id; q.walk.yaw = r_.range(-3, 3); rats_.push_back(q); }
        for (int i = 0; i < std::clamp((int)(area / 28), 2, 7); ++i) bugs_.push_back({spot() + Y * 0.004f, r_.range(-3, 3), r_.range(0, 5), 0, id});
    }
    for (const Marker& k : m.markers) {
        if (k.name == "dead") fuses_.push_back({k.pos, m.roomAt({k.pos.x, 0.5f, k.pos.z}), r_.range(1, 9), 0});
        if (k.name.rfind("body", 0) == 0) { Body b = corpse(k.name[4] - '0', k.pos, k.yaw, r_); b.room = m.roomAt({k.pos.x, 0.5f, k.pos.z}); bodies_.push_back(b); }
    }
}
void Ambient::scare(const vec3& p, float loud) {
    const float d = std::min(9.0f, loud * 0.6f);
    for (Rat& q : rats_) if (glm::length(q.walk.pos - p) < d) q.wait = 0;
    for (Bug& q : bugs_) if (glm::length(q.pos - p) < d) q.run = std::max(q.run, r_.range(0.6f, 1.6f));
}
void Ambient::update(float dt, const Map& m, const vec3& eye, bool quiet, std::vector<GameEvent>& ev) {
    const int here = m.roomAt(eye);
    for (Drip& d : drips_) {
        const float fall = std::sqrt(2 * std::max(0.1f, d.top.y - d.floor) / 9.8f), was = d.t;
        d.t += dt;
        if (was < fall && d.t >= fall && glm::length(vec3(d.top.x, d.floor, d.top.z) - eye) < 10) sfx(ev, SND_DRIP, {d.top.x, d.floor, d.top.z}, 0.22f, r_.range(0.75f, 1.3f));
        if (d.t > d.period + fall) d.t = 0;
    }
    flash_ = std::max(0.0f, flash_ - dt * 6);
    for (Fuse& f : fuses_) {
        if ((f.t -= dt) > 0) continue;
        if (f.lit <= 0) f.lit = r_.range(1, 4);
        f.lit -= 1;
        f.t = f.lit > 0 ? r_.range(0.05f, 0.25f) : r_.range(4, 14);
        if (glm::length(f.pos - eye) > 16) continue;
        for (int i = 0; i < 9 && sparks_.size() < 90; ++i) sparks_.push_back({f.pos, r_.unit() * 1.3f + vec3(0, 0.3f, 0), r_.range(0.4f, 1.1f)});
        flash_ = 1;
        flashAt_ = f.pos - Y * 0.15f;
        sfx(ev, SND_STUN, f.pos, 0.16f, r_.range(1.5f, 2.2f));
    }
    for (size_t i = 0; i < sparks_.size();) {
        Spark& s = sparks_[i];
        s.vel.y -= 7 * dt;
        s.pos += s.vel * dt;
        if (s.pos.y < 0.01f) { s.pos.y = 0.01f; s.vel *= vec3(0.6f, -0.35f, 0.6f); }
        if ((s.life -= dt) <= 0) { s = sparks_.back(); sparks_.pop_back(); } else ++i;
    }
    for (Rat& q : rats_) {
        const float d = glm::length(q.walk.pos - eye);
        if (d > 24) continue;
        if (d < 2.2f && q.run <= 0) q.wait = 0;
        q.wait -= dt;
        if (q.wait <= 0 && q.walk.done()) {   // off to another corner, away from whoever is near
            vec3 to = m.nav.random(r_, q.room);
            for (int k = 0; k < 3; ++k) { const vec3 o = m.nav.random(r_, q.room); if (d < 5 && xzDist(o, eye) > xzDist(to, eye)) to = o; }
            q.walk.route(m, to);
            q.run = 1;
            q.wait = r_.range(2, 10);
            if (d < 7 && r_.chance(0.6f)) sfx(ev, SND_SQUEAK, q.walk.pos, 0.22f, r_.range(0.9f, 1.3f));
            if (d < 7) sfx(ev, SND_SKITTER, q.walk.pos, 0.14f, 1.5f);
        }
        if (!q.walk.done()) { q.walk.step(dt, 3.4f, 14); q.phase += dt * 30; } else q.run = 0;
    }
    for (Bug& q : bugs_) {
        const float d = glm::length(q.pos - eye);
        if (d > 11) continue;
        if (d < 1.5f) q.run = std::max(q.run, 0.8f);
        if ((q.wait -= dt) < 0) { q.wait = r_.range(1, 6); if (q.run <= 0) q.run = r_.range(0.1f, 0.5f); q.yaw += r_.range(-1.5f, 1.5f); }
        if (q.run > 0) {
            q.run -= dt;
            const vec3 to = q.pos + vec3(std::sin(q.yaw), 0, std::cos(q.yaw)) * (dt * 1.1f);
            const Rect& r = m.rooms[q.room].r;
            if (r.in(to.x, to.z, 0.35f)) q.pos = to; else q.yaw += 2.2f;
        }
    }
    if ((buzz_ -= dt) < 0) for (const Body& b : bodies_) if (glm::length(b.pos - eye) < 4) { buzz_ = 1.5f; sfx(ev, SND_FLIES, b.pos, 0.20f, r_.range(0.9f, 1.1f)); break; }
    if (!quiet && here >= 0 && (groan_ -= dt) < 0) {   // the building settles, or something moves in it
        groan_ = r_.range(9, 26);
        const vec3 p = eye + flat(r_.unit()) * r_.range(9, 18);
        switch (r_.i(6)) {
        case 0: sfx(ev, SND_DOOR, p, 0.35f, 0.4f); break;
        case 1: sfx(ev, SND_CLANG, p, 0.30f, 0.45f); break;
        case 2: sfx(ev, SND_ELEVATOR, p, 0.22f, 0.5f); break;
        case 3: sfx(ev, SND_SCREAM_A, p, 0.10f, 0.7f); break;
        case 4: sfx(ev, SND_THUD, p, 0.40f, 0.6f); break;
        default: sfx(ev, SND_SKITTER, p + Y * 2.0f, 0.25f, 0.8f); break;
        }
    }
}
bool Ambient::flash(DynLight& l) const {
    if (flash_ <= 0.02f) return false;
    l.pos = flashAt_;
    l.dir = -Y;
    l.cosHalf = 0;
    l.radius = 9;
    l.color = {0.75f, 0.88f, 1.0f};
    l.intensity = 2.6f * flash_;
    return true;
}
void Ambient::draw(Builder& b, const std::vector<uint8_t>& vis, const vec3& eye, const vec3& look, float t, bool lamp, const CollisionWorld& w) const {
    const Mat water(M_PLAIN, vec3(0.55f, 0.65f, 0.7f), 0.3f), fur(M_FABRIC, vec3(0.28f, 0.24f, 0.22f)), pink(M_PLAIN, vec3(0.75f, 0.45f, 0.42f)), shell(M_PLAIN, vec3(0.10f, 0.045f, 0.02f), 0.2f), black(M_PLAIN, vec3(0.015f));
    for (const Drip& d : drips_) {
        if (!seen(vis, d.room) || xzDist(d.top, eye) > 12) continue;
        const float H = d.top.y - d.floor, fall = std::sqrt(2 * std::max(0.1f, H) / 9.8f);
        b.decal({d.top.x, d.floor + 0.006f, d.top.z}, Y, Z, 0.55f, 0.55f, D_PUDDLE, vec3(1), 0.9f, 4);
        if (d.t < fall) { const float y = d.top.y - 4.9f * d.t * d.t; b.cyl({d.top.x, y - 0.012f, d.top.z}, {d.top.x, y + 0.03f, d.top.z}, 0.007f, 0.001f, 5, water); }
        else if (d.t < fall + 0.28f) {
            const float k = (d.t - fall) / 0.28f;
            b.torus({d.top.x, d.floor + 0.008f, d.top.z}, Y, 0.02f + 0.11f * k, 0.003f * (1 - k) + 0.0004f, 12, 3, water);
            for (int i = 0; i < 4; ++i) { const float a = i * 1.57f + d.top.x; b.sphere({d.top.x + std::cos(a) * 0.09f * k, d.floor + 0.25f * k * (1 - k) + 0.01f, d.top.z + std::sin(a) * 0.09f * k}, vec3(0.005f), water, 3, 4); }
        } else b.sphere(d.top, vec3(0.007f, 0.011f, 0.007f) * std::min(1.0f, (d.t - fall) / d.period), water, 3, 5);
    }
    for (const Steam& s : steam_) {
        if (!seen(vis, s.room) || glm::length(s.pos - eye) > 15) continue;
        const float on = smooth01(std::sin(t * 0.45f + s.phase) * 2.0f + 0.4f);
        b.cyl(s.pos - s.dir * 0.08f, s.pos + s.dir * 0.03f, 0.03f, 0.022f, 7, Mat(M_METAL, vec3(0.5f), 0.5f, 1));
        if (on < 0.03f) continue;
        for (int i = 0; i < 7; ++i) { const float k = std::fmod(t * 0.9f + i / 7.0f + s.phase, 1.0f); b.billboard(s.pos + s.dir * (0.05f + 1.0f * k) + Y * (0.35f * k * k) + vec3(std::sin(t * 3 + i), 0, std::cos(t * 2.6f + i)) * (0.05f * k), eye, 0.10f + 0.75f * k, D_SOFT, vec3(0.62f, 0.66f, 0.68f), 0.16f * on * (1 - k) * std::min(1.0f, k * 8), 0); }
    }
    for (const Spark& s : sparks_) { const float v = glm::length(s.vel); if (v > 0.01f) b.cyl(s.pos - s.vel * 0.018f, s.pos, 0.0005f, 0.0035f, 4, Glow(glm::mix(vec3(1, 0.45f, 0.1f), vec3(1, 0.9f, 0.7f), std::min(1.0f, s.life)), 6)); }
    if (flash_ > 0.02f) b.billboard(flashAt_ + Y * 0.12f, eye, 0.8f * flash_, D_SPARK, {0.8f, 0.9f, 1.0f}, 0.9f, 1);
    for (const Rat& q : rats_) {
        if (!seen(vis, q.room) || glm::length(q.walk.pos - eye) > 14) continue;
        auto s = b.at(q.walk.pos, q.walk.yaw);
        const bool go = !q.walk.done();
        const float h = go ? 0.012f * std::fabs(std::sin(q.phase)) : 0, sniff = go ? 0 : 0.012f * std::sin(t * 9 + q.phase);
        b.sphere({0, 0.042f + h, -0.02f}, {0.034f, 0.036f, 0.068f}, fur, 6, 9);
        b.sphere({0, 0.044f + h + sniff, 0.06f}, {0.021f, 0.021f, 0.036f}, fur, 5, 8);
        b.sphere({0, 0.040f + h + sniff, 0.096f}, vec3(0.005f), pink, 3, 5);
        for (int e = -1; e <= 1; e += 2) { b.sphere({e * 0.016f, 0.064f + h + sniff, 0.05f}, {0.010f, 0.011f, 0.003f}, pink, 4, 6); b.sphere({e * 0.014f, 0.050f + h + sniff, 0.076f}, vec3(0.0035f), black, 3, 5); for (int k = 0; k < 2; ++k) { const float a = go ? 0.022f * std::sin(q.phase + k * 3.1f + e) : 0; b.cyl({e * 0.022f, 0.03f, k ? 0.03f : -0.06f}, {e * 0.026f, 0.002f, (k ? 0.036f : -0.052f) + a}, 0.006f, 0.004f, 4, pink); } }
        b.tube({{0, 0.035f, -0.08f}, {0.01f * std::sin(t * 4 + q.phase), 0.018f, -0.13f}, {0.03f * std::sin(t * 3 + q.phase), 0.008f, -0.19f}}, 0.0045f, 4, pink, false);
    }
    for (const Bug& q : bugs_) {
        if (!seen(vis, q.room) || glm::length(q.pos - eye) > 6) continue;
        auto s = b.at(q.pos, q.yaw);
        b.sphere({0, 0.006f, 0}, {0.0075f, 0.005f, 0.014f}, shell, 4, 7);
        for (int e = -1; e <= 1; e += 2) for (int k = -1; k <= 1; ++k) { const float a = q.run > 0 ? 0.004f * std::sin(t * 70 + k * 2 + e) : 0; b.box({e * 0.011f, 0.004f, k * 0.008f + a}, {0.006f, 0.0008f, 0.0008f}, shell, 0); }
        for (int e = -1; e <= 1; e += 2) b.box({e * 0.004f, 0.008f, 0.021f}, {0.0006f, 0.0006f, 0.009f}, shell, 0);
    }
    for (const Body& q : bodies_) {
        const float d = glm::length(q.pos - eye);
        if (!seen(vis, q.room) || d > 14) continue;
        const Rig& rig = Rig::get(MODEL_PLAYER);
        for (int part : {PART_HEAD, PART_ARM_L, PART_ARM_R, PART_LOWER}) if (!(q.parts & part)) { const vec3 wd = rig.wound(q.pose, part); Gore::stump(b, wd, wd - rig.point(q.pose, rig.chest()), 0.92f, part, 0); }
        if (q.kind == 2) {   // the hook
            const vec3 h = rig.point(q.pose, rig.chest()) - vec3(q.pose.world[rig.chest()][2]) * 0.14f + Y * 0.08f;
            CastHit c;
            const float top = w.raycast(h + Y * 0.3f, Y, 9, c) ? c.point.y : 3.0f;
            const Mat st(M_METAL, vec3(0.55f, 0.5f, 0.46f), 0.7f, 1);
            b.tube({h + vec3(0, 0.34f, 0), h + vec3(0, 0.12f, -0.03f), h + vec3(0, -0.02f, 0.0f), h + vec3(0, 0.04f, 0.06f)}, 0.010f, 6, st);
            int i = 0;
            for (float y = h.y + 0.36f; y < top; y += 0.055f, ++i) b.torus({h.x, y, h.z}, i & 1 ? X : Z, 0.022f, 0.006f, 7, 4, st);
        }
        if (d < 6) for (int i = 0; i < 9; ++i) { const float a = t * (2.1f + i * 0.37f) + i * 1.9f; const vec3 p = q.wound + vec3(std::cos(a) * (0.14f + 0.03f * i), 0.12f + 0.11f * std::sin(a * 1.7f + i), std::sin(a * 1.13f) * (0.14f + 0.03f * i)); b.box(p, vec3(0.0035f), black, 0); }
    }
    if (lamp) for (int i = 0; i < 34; ++i) {   // dust in the beam of the head lamp
        const uint32_t h = (uint32_t)i * 2654435761u;
        const vec3 c(3.4f, 2.2f, 3.4f), o((h & 1023) / 1023.0f, (h >> 10 & 1023) / 1023.0f, (h >> 20 & 1023) / 1023.0f);
        vec3 p = o * c + vec3(0.09f * t, -0.03f * t, 0.05f * t) + vec3(std::sin(t * 0.5f + i), std::sin(t * 0.4f + i * 2), std::cos(t * 0.6f + i)) * 0.12f - eye;
        p = eye + (p - c * glm::floor(p / c)) - c * 0.5f;
        const vec3 d = p - eye;
        const float l = glm::length(d), k = glm::dot(d / std::max(l, 0.01f), look);
        if (k > 0.8f && l > 0.35f) b.billboard(p, eye, 0.009f + 0.004f * (i % 3), D_SOFT, vec3(1, 0.95f, 0.85f), 0.5f * std::min(1.0f, (k - 0.8f) * 8) * std::min(1.0f, (l - 0.35f) * 3), 1);
    }
}
void Ambient::addChars(std::vector<CharDraw>& out, const std::vector<uint8_t>& vis, const vec3& eye) const {
    int n = 0;
    for (const Body& q : bodies_) {
        if (n >= 6 || (int)out.size() >= kMaxChars || !seen(vis, q.room) || glm::length(q.pos - eye) > 20) continue;
        ++n;
        CharDraw c;
        c.skin = q.skin;
        Rig::get(MODEL_PLAYER).skin(q.pose, c, q.parts);
        c.center = q.pos;
        c.blood = 0.42f;
        c.wound = glm::vec4(q.wound, 0.30f);
        c.glow = 0;
        c.room = q.room;
        out.push_back(c);
    }
}

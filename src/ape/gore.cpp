#include "ape/gore.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::vec3;

void Gore::clear() {
    gibs_.clear();
    drops_.clear();
    decals_.clear();
}

bool Gore::cast(const vec3& from, const vec3& dir, float dist, float radius, CastHit& hit) const {
    return world_ && dist > 1e-6f && world_->sphereCast(from, radius, dir, dist, hit);
}

void Gore::blood(const vec3& pos, const vec3& dir, int count, float speed, float spread) {
    vec3 d = glm::length(dir) > 1e-5f ? glm::normalize(dir) : vec3(0, 1, 0);
    for (int i = 0; i < count; ++i) {
        if (drops_.size() >= kMaxDrops) drops_.erase(drops_.begin());
        Drop dr;
        dr.pos = pos;
        dr.vel = glm::normalize(d + rng_.unit() * spread) * speed * rng_.range(0.4f, 1.2f);
        dr.life = rng_.range(1.0f, 2.2f);
        dr.size = rng_.range(0.012f, 0.03f);
        dr.fresh = true;
        drops_.push_back(dr);
    }
}

int Gore::gib(int kind, const vec3& pos, const vec3& vel, const ApeLook& look, float size, float bleedSeconds, const glm::quat& rot, int parts) {
    if (gibs_.size() >= kMaxGibs) {   // recycle the oldest settled one
        size_t pick = 0;
        for (size_t i = 0; i < gibs_.size(); ++i)
            if (gibs_[i].settled) { pick = i; break; }
        gibs_.erase(gibs_.begin() + pick);
    }
    Gib g;
    g.id = nextId_++;
    g.kind = kind;
    g.pos = pos;
    g.vel = vel;
    g.rot = rot;
    g.spin = rng_.unit() * 6.0f;
    g.look = look;
    g.size = size;
    g.bleed = bleedSeconds;
    g.parts = parts;
    gibs_.push_back(g);
    return g.id;
}

void Gore::burst(const ApeFigure& f, const vec3& vel) {
    const vec3 c = f.pos;
    gib(G_HEAD, apeHeadPos(f), vel + rng_.unit() * 2.5f + vec3(0, 2.5f, 0), f.look, f.scale, 3.0f);
    gib(G_ARM, apeShoulder(f, 0), vel + rng_.unit() * 3.0f + vec3(0, 1.5f, 0), f.look, f.scale, 2.5f);
    gib(G_ARM, apeShoulder(f, 1), vel + rng_.unit() * 3.0f + vec3(0, 1.5f, 0), f.look, f.scale, 2.5f);
    gib(G_TORSO_LOW, apeWaist(f), vel + rng_.unit() * 2.0f + vec3(0, 1.0f, 0), f.look, f.scale, 3.0f);
    gib(G_TORSO_TOP, c, vel + rng_.unit() * 2.0f + vec3(0, 2.0f, 0), f.look, f.scale, 3.5f);
    for (int i = 0; i < 6; ++i) gib(i % 3 == 0 ? G_BONE : G_CHUNK, c + rng_.unit() * 0.15f, vel + rng_.unit() * 5.0f + vec3(0, 3, 0), f.look, f.scale * rng_.range(0.6f, 1.2f), 1.0f);
    blood(c, vec3(0, 1, 0), 60, 5.0f, 1.0f);
}

void Gore::splat(const vec3& pos, const vec3& normal, float size, bool fresh) { addDecal(pos, normal, size, fresh); }

void Gore::pool(const vec3& pos, float size) {
    CastHit h;
    if (cast(pos + vec3(0, 0.3f, 0), vec3(0, -1, 0), 3.0f, 0.0f, h)) addDecal(h.point, h.normal, size, true);
}

void Gore::addDecal(const vec3& p, const vec3& n, float size, bool fresh) {
    if (decals_.size() >= kMaxDecals) decals_.erase(decals_.begin());
    Decal d;
    d.pos = p + n * 0.012f;
    d.normal = glm::normalize(n);
    d.size = size;
    d.age = 0;
    d.spin = rng_.range(0, 6.28f);
    d.fresh = fresh;
    d.seed = (int)rng_.next();
    decals_.push_back(d);
}

vec3 Gore::gibPos(int id) const {
    for (const Gib& g : gibs_) if (g.id == id) return g.pos;
    return vec3(0);
}
vec3 Gore::gibVel(int id) const {
    for (const Gib& g : gibs_) if (g.id == id) return g.vel;
    return vec3(0);
}
void Gore::setGibVel(int id, const vec3& v) {
    for (Gib& g : gibs_) if (g.id == id) { g.vel = v; g.settled = false; }
}
size_t Gore::settledCount() const {
    size_t n = 0;
    for (const Gib& g : gibs_) n += g.settled;
    return n;
}

void Gore::update(float dt) {
    dt = std::min(dt, 1.0f / 20.0f);
    // droplets
    for (size_t i = 0; i < drops_.size();) {
        Drop& d = drops_[i];
        d.vel.y -= 9.8f * dt;
        const float dist = glm::length(d.vel) * dt;
        bool dead = false;
        CastHit h;
        if (dist > 1e-6f && cast(d.pos, glm::normalize(d.vel), dist, 0.0f, h)) {
            d.pos = h.point;
            if (rng_.chance(0.55f)) addDecal(h.point, h.normal, d.size * rng_.range(2.0f, 4.5f), d.fresh);
            lastWall_ = h.normal.y < 0.5f;
            dead = true;
        } else {
            d.pos += d.vel * dt;
        }
        d.life -= dt;
        if (dead || d.life <= 0) drops_.erase(drops_.begin() + i);
        else ++i;
    }
    // decals darken as they dry
    for (Decal& dc : decals_) { dc.age += dt; if (dc.age > 8.0f) dc.fresh = false; }
    // gibs
    for (Gib& g : gibs_) {
        g.age += dt;
        if (g.bleed > 0) {
            g.bleed -= dt;
            g.drip -= dt;
            if (g.drip <= 0) {
                g.drip = g.settled ? 0.12f : 0.035f;
                blood(g.pos, g.settled ? vec3(0, 1, 0) : -glm::normalize(g.vel + vec3(0, 0.01f, 0)) + vec3(0, 0.5f, 0), g.settled ? 1 : 3, g.settled ? 0.8f : 2.0f, 0.6f);
                if (g.settled && rng_.chance(0.25f)) pool(g.pos, 0.18f + 0.05f * g.size);
            }
        }
        if (g.settled) continue;
        g.vel.y -= 9.8f * dt;
        const float r = 0.09f * g.size + 0.03f;
        const float dist = glm::length(g.vel) * dt;
        CastHit h;
        if (dist > 1e-6f && cast(g.pos, glm::normalize(g.vel), dist + 0.002f, r, h)) {
            g.pos += glm::normalize(g.vel) * std::max(0.0f, h.distance - 0.002f);
            const float vn = glm::dot(g.vel, h.normal);
            const bool floorish = h.normal.y > 0.6f;
            if (vn < -1.5f) {   // a hard hit: splat
                addDecal(h.point + h.normal * 0.0f, h.normal, 0.25f * g.size + 0.1f, true);
                blood(h.point + h.normal * 0.05f, h.normal, 6, 2.5f, 0.8f);
                lastWall_ = !floorish;
            }
            g.vel -= (1.0f + 0.28f) * vn * h.normal;
            g.vel *= floorish ? 0.78f : 0.7f;
            g.spin *= 0.6f;
            ++g.bounces;
            if (floorish && glm::length(g.vel) < 0.9f) {
                g.settled = true;
                g.vel = vec3(0);
                // lie flat: keep the yaw, drop the tilt
                g.rot = glm::angleAxis(std::atan2(2.0f * (g.rot.w * g.rot.y + g.rot.x * g.rot.z), 1.0f - 2.0f * (g.rot.y * g.rot.y + g.rot.z * g.rot.z)), vec3(0, 1, 0)) *
                        glm::angleAxis(g.kind == G_ARM || g.kind == G_BONE ? 0.0f : -1.5707963f * 0.0f, vec3(1, 0, 0));
                g.pos.y = h.point.y + 0.08f * g.size;
            }
        } else {
            g.pos += g.vel * dt;
        }
        const float sp = glm::length(g.spin);
        if (sp > 1e-4f && !g.settled) g.rot = glm::normalize(glm::angleAxis(sp * dt, g.spin / sp) * g.rot);
        if (g.age > 14.0f) g.settled = true;
    }
}

void Gore::draw(DecorBuilder& b, const vec3& eye) const {
    // decals: ragged fans lying on their surface
    for (const Decal& d : decals_) {
        const vec3 up = std::fabs(d.normal.y) < 0.95f ? vec3(0, 1, 0) : vec3(1, 0, 0);
        const vec3 u = glm::normalize(glm::cross(up, d.normal)), v = glm::cross(d.normal, u);
        const int col = d.fresh ? (d.seed & 1 ? DC_BLOOD_BRIGHT : DC_BLOOD) : DC_BLOOD;
        const int segs = 7;
        vec3 ring[segs + 1];
        uint32_t s = (uint32_t)d.seed;
        for (int i = 0; i < segs; ++i) {
            s = s * 1664525u + 1013904223u;
            const float r = d.size * (0.45f + 0.55f * ((s >> 9) & 255) / 255.0f);
            const float a = d.spin + 6.2831853f * i / segs;
            ring[i] = d.pos + (u * std::cos(a) + v * std::sin(a)) * r;
        }
        ring[segs] = ring[0];
        for (int i = 0; i < segs; ++i) b.tri(d.pos, ring[i + 1], ring[i], d.normal, d.normal, d.normal, col);
    }
    // droplets: tiny camera-facing quads
    for (const Drop& d : drops_) {
        const vec3 to = glm::normalize(eye - d.pos);
        const vec3 r = glm::normalize(glm::cross(vec3(0, 1, 0), to) + vec3(1e-4f, 0, 0)) * d.size, u = glm::cross(to, r);
        b.quad(d.pos - r - u, d.pos + r - u, d.pos + r + u, d.pos - r + u, DC_BLOOD_BRIGHT);
    }
    // gibs
    for (const Gib& g : gibs_) {
        drawGib(b, g.kind, g.look, g.size, std::min(1.0f, g.age * 0.6f), g.parts, glm::translate(glm::mat4(1.0f), g.pos) * glm::mat4_cast(g.rot));
    }
    b.setTransform(glm::mat4(1.0f));
}

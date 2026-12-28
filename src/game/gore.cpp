#include "game/gore.h"

#include <glm/gtc/matrix_transform.hpp>

#include "audio/audio.h"
#include "game/husk.h"
#include "game/things.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);
static const Mat kBone(M_PLAIN, vec3(0.80f, 0.72f, 0.56f), 0.05f), kMarrow(M_FLESH, vec3(0.62f, 0.2f, 0.2f), 0, 0.1f), kFlesh(M_FLESH, vec3(0.58f, 0.16f, 0.17f), 0, 0.22f), kDark(M_FLESH, vec3(0.30f, 0.07f, 0.09f), 0, 0.2f), kFat(M_FLESH, vec3(0.82f, 0.52f, 0.46f), 0, 0.2f), kGut(M_FLESH, vec3(0.78f, 0.36f, 0.36f), 0, 0.12f);

glm::mat4 Piece::move() const { return glm::translate(glm::mat4(1), pos) * glm::mat4_cast(rot) * glm::translate(glm::mat4(1), -origin); }

void Gore::clear() { drops_.clear(); stains_.clear(); pieces.clear(); bits_.clear(); ropes_.clear(); tears_.clear(); }
const Piece* Gore::find(uint32_t id) const { for (const Piece& p : pieces) if (p.id == id) return &p; return nullptr; }
uint32_t Gore::add(Piece p) {
    if (pieces.size() >= 18) for (size_t i = 0; i < pieces.size(); ++i) if (pieces[i].heldBy < 0) { pieces.erase(pieces.begin() + (long)i); break; }
    p.id = next_++;
    const Rig& g = Rig::get(p.model);
    for (int h = 0; h < 2; ++h) p.handP[h] = p.at(g.point(p.pose, g.hand(h)));
    pieces.push_back(p);
    return p.id;
}

// ---------------------------------------------------------------------------------------------- liquids
void Gore::burst(const vec3& p, const vec3& dir, int n, float speed, Rng& r) {
    for (int i = 0; i < n && drops_.size() < 520; ++i) {
        const float s = r.f();   // many fine ones, a few heavy ones
        drops_.push_back({p + r.unit() * 0.04f, dir * speed * r.range(0.35f, 1.15f) + r.unit() * speed * 0.42f, 0.0025f + 0.0085f * s * s * s, r.range(0.9f, 2.4f)});
    }
}
void Gore::push(const Stain& s) {
    if (stains_.size() >= 240) stains_.erase(stains_.begin());
    stains_.push_back(s);
}
void Gore::stain(const vec3& p, const vec3& n, float size, int layer, Rng& r) {
    vec3 up = r.unit();
    up -= n * glm::dot(up, n);
    if (glm::length(up) < 0.1f) up = std::fabs(n.y) > 0.9f ? Z : Y;
    push({p + n * (0.005f + 0.005f * r.f()), n, glm::normalize(up), size, size, 0, 150, 0, 1.0f, layer, false});
}
void Gore::mark(const vec3& p, const vec3& n, const vec3& up0, float w, float h, int layer, float alpha, float life) {
    vec3 up = up0 - n * glm::dot(up0, n);
    if (glm::length(up) < 0.05f) up = std::fabs(n.y) > 0.9f ? Z : Y;
    push({p + n * (0.006f + 0.0004f * (float)(stains_.size() % 12)), n, glm::normalize(up), w, h, 0, life, 0, alpha, layer, false});
}
void Gore::pool(const vec3& p, const CollisionWorld& w, float size, Rng& r) {
    CastHit h;
    if (!w.raycast(p + Y * 0.1f, -Y, 4, h) || h.normal.y < 0.7f) return;
    const float a = r.range(0, 6.28f);
    push({h.point + Y * (0.004f + 0.003f * r.f()), Y, vec3(std::sin(a), 0, std::cos(a)), size, size * r.range(0.8f, 1.1f), 0, 170, 9, 1.0f, D_POOL, false});
}
void Gore::splash(const vec3& p, const vec3& n, float size, const CollisionWorld& w, Rng& r) {
    stain(p, n, size, D_BLOOD, r);
    stain(p, n, size * 1.7f, D_SPECK, r);
    const bool wall = std::fabs(n.y) < 0.6f;
    const vec3 s = glm::normalize(glm::cross(std::fabs(n.y) > 0.9f ? Z : Y, n)), u = glm::cross(n, s);
    for (int i = 0; i < 7; ++i) {   // rays away from the middle
        const float a = i * 0.898f + r.range(-0.3f, 0.3f), l = size * r.range(0.5f, 0.95f);
        const vec3 d = s * std::cos(a) + u * std::sin(a), c = p + d * (size * 0.22f + l * 0.5f);
        CastHit h;
        if (w.raycast(c + n * 0.15f, -n, 0.25f, h) && glm::dot(h.normal, n) > 0.9f) mark(h.point, n, d, l * 0.62f, l, D_SPRAY);
    }
    if (wall) for (int i = 0; i < 4; ++i) push({p + s * (size * r.range(-0.36f, 0.36f)) + Y * (size * r.range(-0.1f, 0.2f)) + n * (0.008f + 0.002f * i), n, Y, size * r.range(0.35f, 0.7f), size * r.range(0.8f, 1.7f), 0, 170, 7, 1, D_DRIP, true});
}
void Gore::bleed(const vec3& p, const vec3& dir, float t, float power, float dt, Rng& r) {
    const float fade = std::max(0.0f, 1 - t / 7), beat = std::pow(std::max(0.0f, std::sin(t * 8.2f)), 3.0f);
    const float n = (110 * beat * fade + 7) * power * dt;
    const int k = (int)n + (r.f() < n - std::floor(n));
    const vec3 d = glm::length(dir) > 0.01f ? glm::normalize(dir) : Y;
    for (int i = 0; i < k && drops_.size() < 520; ++i) drops_.push_back({p + r.unit() * 0.02f, d * (0.4f + 2.9f * beat * fade * r.range(0.75f, 1.0f)) + r.unit() * 0.28f + Y * (0.7f * beat * fade), r.range(0.003f, 0.0085f), 2.2f});
}
float Gore::wetAt(const vec3& p) const {
    float w = 0;
    for (const Stain& s : stains_) {
        if (s.age > 60 || s.layer == D_HAND || s.layer == D_SPECK || s.w < 0.16f) continue;
        const vec3 d = p - s.pos;
        if (std::fabs(glm::dot(d, s.n)) < 0.18f && glm::length(d) < s.w * 0.36f + 0.05f) w = std::max(w, 1 - s.age / 60);
    }
    return w;
}

// ---------------------------------------------------------------------------------------------- solids
float ballStep(float dt, const CollisionWorld& w, vec3& pos, vec3& vel, float r, float bounce, bool& rest) {
    vel.y -= 9.8f * dt;
    float hitSpeed = 0;
    vec3 move = vel * dt;
    for (int i = 0; i < 3; ++i) {
        const float l = glm::length(move);
        if (l < 1e-6f) break;
        CastHit h;
        if (!w.sphereCast(pos, r, move / l, l, h)) { pos += move; break; }
        pos += move / l * std::max(0.0f, h.distance - 0.002f);
        const float vn = glm::dot(vel, h.normal);
        hitSpeed = std::max(hitSpeed, -vn);
        vel -= h.normal * vn * (1 + (vn < -0.8f ? bounce : 0.0f));
        vel -= (vel - h.normal * glm::dot(vel, h.normal)) * std::min(1.0f, 0.10f + dt * 6);
        move = move * (1 - h.distance / l);
        move -= h.normal * glm::dot(move, h.normal);
        if (h.normal.y > 0.6f && glm::length(vel) < 0.25f) { rest = true; vel = vec3(0); break; }
    }
    vec3 push;
    if (w.depenetrate(pos, r * 0.95f, push)) pos += push;
    return hitSpeed;
}
void Gore::chunks(const vec3& p, const vec3& dir, int n, float speed, Rng& r) {
    for (int i = 0; i < n; ++i) {
        if (bits_.size() >= 110) bits_.erase(bits_.begin());
        const int kind = r.chance(0.22f) ? 1 : r.chance(0.18f) ? 2 : 0;   // bone, fat, meat
        bits_.push_back({p + r.unit() * 0.06f, dir * speed * r.range(0.3f, 1.1f) + r.unit() * speed * 0.5f + Y * 0.8f, r.unit(), r.range(0, 6), r.range(4, 16), r.range(0.012f, 0.036f), 0, kind, false, false, r.next()});
    }
}
void Gore::gut(uint32_t a, const vec3& la, uint32_t b, const vec3& lb, float len, Rng& r) {
    const Piece *A = find(a), *B = find(b);
    if (!A) return;
    if (ropes_.size() >= 14) ropes_.erase(ropes_.begin());
    Rope k;
    const int n = 13;
    const vec3 p = A->at(la), q = B ? B->at(lb) : p + r.unit() * 0.1f;
    for (int i = 0; i < n; ++i) k.p.push_back(glm::mix(p, q, i / (n - 1.0f)) + r.unit() * 0.05f);
    k.q = k.p;
    k.seg = len / (n - 1);
    k.r = r.range(0.015f, 0.021f);
    k.age = 0;
    k.life = 90;
    k.floor = -10;
    k.a = a; k.b = B ? b : 0;
    k.la = la; k.lb = lb;
    k.fixedA = k.fixedB = false;
    k.kind = 0;
    ropes_.push_back(k);
}
void Gore::sinew(const vec3& a, const vec3&, uint32_t piece, const vec3& local, Rng& r) {
    const Piece* B = find(piece);
    if (!B) return;
    for (int s = 0; s < 4; ++s) {
        if (ropes_.size() >= 14) ropes_.erase(ropes_.begin());
        Rope k;
        const vec3 o = r.unit() * 0.045f;
        for (int i = 0; i < 6; ++i) k.p.push_back(glm::mix(a + o, B->at(local) + o, i / 5.0f));
        k.q = k.p;
        k.seg = r.range(0.05f, 0.10f);
        k.r = r.range(0.003f, 0.007f);
        k.age = 0;
        k.life = 4;
        k.floor = -10;
        k.a = 0; k.b = piece;
        k.la = a + o; k.lb = local + o * 0.6f;
        k.fixedA = true;
        k.fixedB = false;
        k.kind = 1;
        ropes_.push_back(k);
    }
}

void Gore::update(float dt, const CollisionWorld& w, Rng& r, std::vector<GameEvent>* ev) {
    tears_.clear();
    time_ += dt;
    for (size_t i = 0; i < drops_.size();) {
        Drop& d = drops_[i];
        d.vel.y -= 9.8f * dt;
        d.life -= dt;
        const vec3 mv = d.vel * dt;
        const float l = glm::length(mv);
        CastHit h;
        if (l > 1e-5f && w.raycast(d.pos, mv / l, l + 0.01f, h)) {
            if (r.f() < 0.15f + d.size * 44) {
                const float sp = glm::length(d.vel), into = std::fabs(glm::dot(d.vel, h.normal)) / std::max(sp, 0.01f), k = d.size * r.range(14, 30);
                if (into < 0.72f && sp > 1.8f) mark(h.point, h.normal, d.vel, k * 1.6f, k * 2.6f, D_SPRAY);   // came in flat: it leaves a streak
                else { stain(h.point, h.normal, k, r.chance(0.3f) ? D_SPECK : D_BLOOD, r); if (std::fabs(h.normal.y) < 0.5f && d.size > 0.006f && r.chance(0.3f)) push({h.point + h.normal * 0.007f, h.normal, Y, k * 0.8f, k * r.range(2.0f, 4.5f), 0, 150, 5, 0.95f, D_DRIP, true}); }
            }
            d.life = 0;
        }
        d.pos += mv;
        if (d.life <= 0) { drops_[i] = drops_.back(); drops_.pop_back(); } else ++i;
    }
    for (size_t i = 0; i < stains_.size();) { stains_[i].age += dt; if (stains_[i].age > stains_[i].life) stains_.erase(stains_.begin() + (long)i); else ++i; }

    for (size_t i = 0; i < bits_.size();) {
        Bit& q = bits_[i];
        q.age += dt;
        if (!q.rest) {
            const float hit = ballStep(dt, w, q.pos, q.vel, q.size * 0.7f, q.kind == 1 ? 0.35f : 0.05f, q.rest);
            q.angle += q.spin * dt;
            if (hit > 0) q.spin *= 0.6f;
            if (hit > 1 && !q.marked) { q.marked = true; stain(q.pos - Y * (q.size * 0.7f - 0.002f), Y, q.size * r.range(4, 9), D_BLOOD, r); if (ev && r.chance(0.25f)) sfx(*ev, SND_SPLAT, q.pos, 0.22f, r.range(1.3f, 1.9f)); }
        }
        if (q.age > 90 || q.pos.y < -4) bits_.erase(bits_.begin() + (long)i); else ++i;
    }

    for (size_t i = 0; i < pieces.size();) {
        Piece& p = pieces[i];
        const Rig& rig = Rig::get(p.model);
        p.age += dt;
        const bool body = p.keep & PART_UPPER;
        if (p.heldBy < 0 && !p.rest) {
            bool rest = false;
            const float hit = ballStep(dt, w, p.pos, p.vel, p.radius, 0.12f, rest);
            const float sp = glm::length(p.spin);
            if (sp > 1e-3f) p.rot = glm::normalize(glm::angleAxis(sp * dt, p.spin / sp) * p.rot);
            p.spin *= hit > 0 ? 0.80f : 0.998f;
            if (hit > 0 && !(p.keep == PART_HEAD)) {   // long things end up lying down
                const vec3 a = p.rot * (body ? vec3(p.pose.world[rig.chest()] * glm::vec4(0, 1, 0, 0)) : p.wound - p.origin);
                if (glm::length(a) > 1e-3f) {
                    const vec3 n = glm::normalize(a);
                    vec3 fl = flat(n);
                    fl = glm::length(fl) > 0.05f ? glm::normalize(fl) : vec3(1, 0, 0);
                    const vec3 ax = glm::cross(n, fl);
                    const float s = glm::length(ax);
                    if (s > 0.02f) { p.rot = glm::normalize(glm::angleAxis(std::min(std::asin(std::min(1.0f, s)), dt * 5.5f), ax / s) * p.rot); rest = false; }
                }
            }
            if (hit > 1.3f) {
                burst(p.pos, Y, 9, 1.3f, r);
                stain(p.pos - Y * (p.radius - 0.01f), Y, r.range(0.3f, 0.6f), D_BLOOD, r);
                if (ev) sfx(*ev, body ? SND_THUD : SND_SPLAT, p.pos, std::min(0.8f, hit * 0.16f), body ? 1.3f : r.range(0.8f, 1.2f));
            } else if (hit > 0 && glm::length(flat(p.vel)) > 0.8f && r.chance(dt * 14)) mark(p.pos - Y * (p.radius - 0.01f), Y, p.vel, 0.25f, 0.45f, D_SMEAR, 0.8f);   // sliding
            if (rest || p.age > 12) { p.rest = p.pos.y > -4; p.spin = vec3(0); }
        }
        const vec3 open = p.at(p.wound), out = p.rot * (p.wound - (body ? rig.point(p.pose, rig.chest()) : p.origin));
        if (p.stump && p.age < p.bleed) bleed(open, out, p.age, body ? 0.75f : 0.4f, dt, r);
        if (p.stump && !p.pooled && p.heldBy < 0 && p.age > 0.7f && p.bleed > 0 && (p.rest || p.age > 2)) { p.pooled = true; pool(open, w, body ? r.range(1.3f, 1.9f) : r.range(0.45f, 0.75f), r); }
        // the arms of a body hang from its shoulders
        if (p.limp && body && (p.age < 9 || p.heldBy >= 0)) {
            const glm::quat inv = glm::inverse(p.rot);
            const float S = std::max(0.2f, p.limbs.scale), reach = 0.60f * S;
            CastHit h;
            const float fl = w.raycast(p.pos + Y * 0.2f, -Y, 5, h) ? h.point.y + 0.045f : -10;
            for (int k = 0; k < 2; ++k) {
                const vec3 sh = p.at(rig.wound(p.pose, k ? PART_ARM_R : PART_ARM_L));
                p.handV[k] = (p.handV[k] + Y * (-9.8f * dt)) * std::exp(-dt * 1.6f);
                const vec3 was = p.handP[k];
                p.handP[k] += p.handV[k] * dt;
                const vec3 d = p.handP[k] - sh;
                const float l = glm::length(d);
                if (l > reach) p.handP[k] = sh + d * (reach / l);
                if (p.handP[k].y < fl) p.handP[k].y = fl;
                p.handV[k] = glm::clamp((p.handP[k] - was) / std::max(dt, 1e-3f), vec3(-9), vec3(9));
                if (p.handP[k].y <= fl + 0.001f) p.handV[k] *= 0.6f;
                p.limbs.hand[k] = p.origin + inv * (p.handP[k] - p.pos);
                const vec3 f = inv * glm::normalize(p.handP[k] - sh + vec3(0, 1e-3f, 0));
                p.limbs.handBasis[k] = basisFT(f, inv * (std::fabs((p.handP[k] - sh).y) > 0.9f * l ? X : Y), k);
                p.limbs.curl[k] = 0.35f;
            }
            const RigPose was = p.pose;
            rig.pose(p.limbs, p.pose);
            (void)was;
            rig.droop(p.pose, inv * -Y, 0.75f * smooth01(p.age / 0.5f));
        }
        if (p.age > p.life || p.pos.y < -4) pieces.erase(pieces.begin() + (long)i); else ++i;
    }

    for (size_t i = 0; i < ropes_.size();) {
        Rope& k = ropes_[i];
        k.age += dt;
        const int n = (int)k.p.size();
        const Piece *A = k.a ? find(k.a) : nullptr, *B = k.b ? find(k.b) : nullptr;
        const bool pa = A || k.fixedA, pb = B || k.fixedB;
        const vec3 ea = A ? A->at(k.la) : k.la, eb = B ? B->at(k.lb) : k.lb;
        if (pa && pb && glm::length(ea - eb) > k.seg * (n - 1) * (k.kind ? 1.6f : 1.35f)) {   // it snaps
            burst(k.p[n / 2], Y, k.kind ? 3 : 16, 1.2f, r);
            if (k.kind) k.fixedA = false; else k.b = 0;
            if (ev && !k.kind) sfx(*ev, SND_SQUELCH, k.p[n / 2], 0.6f, 1.2f);
        }
        const bool asleep = k.age > 9 && (!A || A->rest) && (!B || B->rest);
        if (!asleep) {
            CastHit h;
            if (w.raycast(k.p[n / 2] + Y * 0.15f, -Y, 5, h)) k.floor = h.point.y + k.r * 0.8f;
            const int sub = 2;
            const float d = dt / sub;
            for (int s = 0; s < sub; ++s) {
                for (int j = 0; j < n; ++j) { const vec3 v = (k.p[j] - k.q[j]) * (k.p[j].y <= k.floor + 0.002f ? 0.55f : 0.985f); k.q[j] = k.p[j]; k.p[j] += v + Y * (-9.8f * d * d); }
                for (int it = 0; it < 7; ++it) {
                    if (pa) k.p[0] = ea;
                    if (pb && (k.b || k.fixedB)) k.p[n - 1] = eb;
                    for (int j = 0; j + 1 < n; ++j) { const vec3 e = k.p[j + 1] - k.p[j]; const float l = glm::length(e); if (l > 1e-5f && (l > k.seg || !k.kind)) { const vec3 c = e * (0.5f * (l - k.seg) / l); k.p[j] += c; k.p[j + 1] -= c; } }
                    for (vec3& q : k.p) q.y = std::max(q.y, k.floor);
                }
            }
        }
        if (k.age > k.life || (!A && !B && !k.fixedA && k.kind) || k.p[0].y < -5) ropes_.erase(ropes_.begin() + (long)i); else ++i;
    }
}

void Gore::stump(Builder& b, const vec3& p, const vec3& dir, float s, int part, float t) {
    const vec3 z = glm::length(dir) > 1e-4f ? glm::normalize(dir) : Y, up = std::fabs(z.y) > 0.95f ? X : Y;
    const vec3 x = glm::normalize(glm::cross(up, z)), y = glm::cross(z, x);
    auto sc = b.with(glm::mat4(glm::vec4(x, 0), glm::vec4(y, 0), glm::vec4(z, 0), glm::vec4(p, 1)) * glm::scale(glm::mat4(1), vec3(s)));
    const bool waist = part & (PART_LOWER | PART_UPPER), neck = part & PART_HEAD;
    const float R = waist ? 0.125f : neck ? 0.070f : 0.066f;
    // the cut: a rim of skin and fat, muscle inside it
    b.sphere({0, 0, 0}, vec3(R * 1.18f, R * 1.1f, R * 0.42f), kFlesh, 6, 14);
    b.torus({0, 0, R * 0.12f}, Z, R * 1.02f, R * 0.13f, 16, 5, kFat);
    for (int i = 0; i < (waist ? 9 : 6); ++i) {   // bundles of muscle, torn at different lengths
        const float a = i * (waist ? 0.698f : 1.047f), q = R * (waist ? 0.72f : 0.62f), l = R * (0.45f + 0.35f * std::sin(i * 2.7f));
        b.cyl(vec3(std::cos(a) * q, std::sin(a) * q, 0), vec3(std::cos(a + 0.12f) * q * 0.9f, std::sin(a + 0.12f) * q * 0.9f, R * 0.25f + l), R * 0.26f, R * 0.13f, 6, i % 3 ? kFlesh : kDark);
    }
    for (int i = 0; i < 9; ++i) {   // rags of skin
        const float a = i * 0.698f + 0.3f, w = 0.24f, l = R * (0.55f + 0.5f * std::fabs(std::sin(i * 1.9f))), sag = 0.10f * std::sin(t * 3 + i);
        const vec3 e(std::cos(a) * R * 1.28f, std::sin(a) * R * 1.28f, l * (1 + sag));
        const vec3 q[4] = {vec3(std::cos(a - w) * R * 1.12f, std::sin(a - w) * R * 1.12f, 0), vec3(std::cos(a + w) * R * 1.12f, std::sin(a + w) * R * 1.12f, 0), e + vec3(std::cos(a + w), std::sin(a + w), 0) * R * 0.05f, e - vec3(std::cos(a + w), std::sin(a + w), 0) * R * 0.05f};
        b.quad(q[0], q[1], q[2], q[3], kFlesh);
        b.quad(q[1], q[0], q[3], q[2], kDark);
    }
    if (waist) {   // the spine, and what was packed around it
        for (int i = 0; i < 4; ++i) { const float k = 0.02f + i * 0.036f; b.cyl({0, -R * 0.45f, k}, {0, -R * 0.45f, k + 0.026f}, 0.027f - i * 0.002f, 0.027f - i * 0.002f, 9, kBone); b.cyl({0, -R * 0.45f, k + 0.026f}, {0, -R * 0.45f, k + 0.036f}, 0.021f, 0.021f, 8, kMarrow); b.box({0, -R * 0.45f - 0.03f, k + 0.013f}, {0.006f, 0.018f, 0.009f}, kBone, 0.003f); for (int e = -1; e <= 1; e += 2) b.box({e * 0.032f, -R * 0.45f, k + 0.013f}, {0.014f, 0.006f, 0.007f}, kBone, 0.003f); }
        for (int i = 0; i < 6; ++i) { const float a = 0.5f + i * 0.42f; std::vector<vec3> c; for (int j = 0; j <= 5; ++j) { const float u = j / 5.0f; c.push_back({std::cos(a + u * 1.3f) * R * (0.55f + 0.2f * std::sin(i + u * 5)), std::sin(a + u * 1.3f) * R * 0.55f + 0.01f, 0.03f + 0.05f * std::sin(u * 3.14f + i * 0.5f)}); } b.tube(c, 0.017f, 6, kGut); }
        b.sphere({R * 0.4f, 0.01f, 0.045f}, {0.045f, 0.035f, 0.03f}, kDark, 6, 9);
    } else if (neck) {
        for (int i = 0; i < 3; ++i) { const float k = 0.02f + i * 0.032f; b.cyl({0, -0.018f, k}, {0, -0.018f, k + 0.024f}, 0.021f - i * 0.002f, 0.021f - i * 0.002f, 9, kBone); b.cyl({0, -0.018f, k + 0.024f}, {0, -0.018f, k + 0.032f}, 0.016f, 0.016f, 8, kMarrow); }
        b.tube({{0, 0.026f, 0}, {0, 0.028f, 0.05f}, {0.004f, 0.034f, 0.078f}}, 0.013f, 8, Mat(M_FLESH, vec3(1, 0.75f, 0.68f), 0, 0.1f));   // windpipe
        b.sphere({0.004f, 0.034f, 0.078f}, vec3(0.009f, 0.009f, 0.004f), Mat(M_PLAIN, vec3(0.03f, 0, 0)), 4, 8);
        for (int e = -1; e <= 1; e += 2) b.tube({{e * 0.034f, 0.01f, 0}, {e * 0.038f, 0.012f, 0.045f}, {e * 0.05f, -0.004f - 0.01f * std::sin(t * 8), 0.07f}}, 0.0055f, 6, Mat(M_FLESH, vec3(0.8f, 0.2f, 0.2f), 0, 0.1f));
    } else {
        b.cyl({0, 0, 0}, {0, 0, 0.075f}, 0.021f, 0.018f, 9, kBone);
        b.sphere({0, 0, 0.082f}, {0.030f, 0.027f, 0.024f}, kBone, 7, 10);   // the ball of the joint
        b.sphere({0.012f, 0.008f, 0.098f}, {0.012f, 0.010f, 0.008f}, kMarrow, 4, 7);
        for (int i = 0; i < 3; ++i) { const float a = i * 2.1f; b.tube({vec3(std::cos(a), std::sin(a), 0) * 0.035f, vec3(std::cos(a) * 0.042f, std::sin(a) * 0.042f, 0.05f), vec3(std::cos(a + 0.4f) * 0.05f, std::sin(a + 0.4f) * 0.05f - 0.03f, 0.085f)}, 0.0045f, 5, i ? Mat(M_FLESH, vec3(1, 0.8f, 0.7f), 0, 0.1f) : Mat(M_FLESH, vec3(0.8f, 0.2f, 0.2f), 0, 0.1f)); }
    }
}
void Gore::draw(Builder& b, const vec3& eye) const {
    const Mat wet(M_PLAIN, {0.40f, 0.006f, 0.012f}, 0.1f, 1, 0.10f);
    for (const Drop& d : drops_) {
        const float far = glm::length(d.pos - eye);
        if (far > 14 || far < 0.3f) continue;
        const float sp = glm::length(d.vel);
        const vec3 v = sp > 0.1f ? d.vel / sp : Y;
        b.cyl(d.pos - v * d.size * std::min(7.0f, 1.2f + sp * 1.3f), d.pos, d.size * 0.10f, d.size, 6, wet, false);
        b.cyl(d.pos, d.pos + v * d.size * 0.9f, d.size, d.size * 0.35f, 6, wet);
    }
    for (const Stain& s : stains_) {
        if (glm::length(s.pos - eye) > 20) continue;
        const float g = s.grow > 0 ? std::sqrt(std::min(1.0f, 0.02f + s.age / s.grow)) : 1.0f, a = s.alpha * smooth01((s.life - s.age) / 15), dry = glm::mix(1.0f, 0.55f, smooth01(s.age / 70));
        const vec3 col = vec3(dry, dry * 0.95f, dry * 0.9f);
        if (s.hang) b.decal(s.pos - Y * (s.h * g * 0.5f), s.n, s.up, s.w, s.h * g, s.layer, col, a, 4);
        else b.decal(s.pos, s.n, s.up, s.w * g, s.h * g, s.layer, col, a, 4);
    }
    for (const Bit& q : bits_) {
        if (glm::length(q.pos - eye) > 14) continue;
        auto s = b.with(glm::translate(glm::mat4(1), q.pos) * glm::rotate(glm::mat4(1), q.angle, q.axis));
        if (q.kind == 1) b.cyl({0, -q.size * 1.3f, 0}, {q.size * 0.3f, q.size * 1.3f, 0}, q.size * 0.36f, q.size * 0.08f, 5, kBone);
        else b.rock({0, 0, 0}, {q.size, q.size * 0.62f, q.size * 0.8f}, q.seed, q.kind == 2 ? kFat : kFlesh, 0);
    }
    for (const Rope& k : ropes_) {
        if (glm::length(k.p[0] - eye) > 16) continue;
        if (k.kind) { b.tube(k.p, k.r, 4, kDark, false); continue; }
        std::vector<vec3> c;   // gut: smooth, with a wobble in it
        for (size_t i = 0; i + 1 < k.p.size(); ++i) { const vec3 p0 = k.p[i ? i - 1 : 0], p1 = k.p[i], p2 = k.p[i + 1], p3 = k.p[std::min(i + 2, k.p.size() - 1)]; for (int j = 0; j < 2; ++j) { const float t = j * 0.5f; c.push_back(0.5f * (2.0f * p1 + (p2 - p0) * t + (2.0f * p0 - 5.0f * p1 + 4.0f * p2 - p3) * t * t + (3.0f * p1 - p0 - 3.0f * p2 + p3) * t * t * t) + vec3(std::sin(i * 2.1f + j), 0, std::cos(i * 1.7f + j)) * 0.012f); } }
        c.push_back(k.p.back());
        b.tube(c, k.r, 6, kGut);
    }
    for (const Tear& t : tears_) {   // about to give: threads across the gap, the red showing between them
        const vec3 d = glm::length(t.d) > 1e-3f ? glm::normalize(t.d) : Y, x = glm::normalize(glm::cross(d, std::fabs(d.y) > 0.9f ? X : Y)), y = glm::cross(d, x);
        const float gap = 0.03f + t.k * 0.30f, R = 0.075f * (1 - t.k * 0.35f);
        b.cyl(t.p - d * gap * 0.5f, t.p + d * gap * 0.5f, R * 0.7f, R * 0.7f, 9, kDark);
        for (int i = 0; i < 11; ++i) { const float a = i * 0.571f, q = R * (1.05f + 0.12f * std::sin(i * 3.0f)), s = 1 - t.k * (0.3f + 0.25f * std::sin(i * 1.7f)); const vec3 o = x * std::cos(a) + y * std::sin(a); b.tube({t.p + o * q - d * gap * 0.62f, t.p + o * q * s + d * (gap * 0.1f * std::sin(i * 2.0f)), t.p + o * q + d * gap * 0.62f}, 0.010f * (1 - t.k * 0.55f), 4, i % 4 ? kFlesh : kFat); }
    }
    for (const Piece& p : pieces) {
        if (glm::length(p.pos - eye) > 18) continue;
        const Rig& rig = Rig::get(p.model);
        if (p.stump) {
            const bool body = p.keep & PART_UPPER;
            const vec3 mid = body ? rig.point(p.pose, rig.chest()) : p.origin;
            if (!body) stump(b, p.at(p.wound), p.rot * (p.wound - mid), 0.95f, p.keep, time_);
            else for (int part : {PART_HEAD, PART_ARM_L, PART_ARM_R, PART_LOWER}) if (!(p.keep & part)) { const vec3 wd = rig.wound(p.pose, part); stump(b, p.at(wd), p.rot * (wd - (part == PART_LOWER ? mid : rig.point(p.pose, rig.hips()) * 0.2f + mid * 0.8f)), 0.95f, part, time_); }
        }
        if (p.hat && (p.keep & PART_HEAD)) { auto s = b.with(p.move() * rig.hatFrame(p.pose)); drawHat(b, p.hat, 0); }
    }
}
void Gore::addChars(std::vector<CharDraw>& out, const Map& m, const vec3& eye) const {
    for (const Piece& p : pieces) {
        if ((int)out.size() >= kMaxChars) return;
        if (glm::length(p.pos - eye) > 26) continue;
        CharDraw c;
        c.skin = p.skin;
        Rig::get(p.model).skin(p.pose, c, p.keep, p.move());
        c.center = p.pos;
        c.blood = p.blood;
        c.wound = glm::vec4(p.at(p.wound), p.stump ? 0.24f : 0.0f);
        c.glow = 0.0f;
        c.room = m.roomAt(p.pos);
        out.push_back(c);
    }
}

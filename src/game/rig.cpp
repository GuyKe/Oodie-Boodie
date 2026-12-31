#include "game/rig.h"

#include <glm/gtc/matrix_transform.hpp>

using glm::mat3;
using glm::mat4;
using glm::quat;
using glm::vec3;

namespace {
vec3 unit(const vec3& v, const vec3& d = vec3(0, 1, 0)) { const float l = glm::length(v); return l > 1e-6f ? v / l : d; }
mat3 frame(const vec3& dir, const vec3& pole) {   // y along the limb, x towards the pole
    const vec3 y = unit(dir), x = unit(pole - y * glm::dot(pole, y), vec3(1, 0, 0));
    return mat3(x, y, glm::cross(x, y));
}
mat4 make(const vec3& p, const mat3& r, float s) { return glm::scale(glm::translate(mat4(1), p) * mat4(r), vec3(s)); }
}  // namespace

quat lookRot(const vec3& fwd, const vec3& up) {
    const vec3 z = unit(fwd, vec3(0, 0, 1));
    const vec3 x = unit(glm::cross(std::fabs(glm::dot(up, z)) > 0.999f ? vec3(1, 0, 0) : up, z), vec3(1, 0, 0));
    return glm::quat_cast(mat3(x, glm::cross(z, x), z));
}
mat3 basisFT(const vec3& f, const vec3& thumb, int hand) {
    const vec3 z = unit(f, vec3(0, 0, 1)), t = unit(thumb - z * glm::dot(thumb, z), vec3(1, 0, 0));
    const vec3 back = hand == 0 ? glm::cross(t, z) : glm::cross(z, t);   // away from the palm
    return mat3(t, back, z);                                              // left-handed for one hand: only used as a pair of frames
}
mat3 basisFromGrip(const quat& c, int hand) { return basisFT(c * vec3(0, -0.25f, -1), c * vec3(0, 1, -0.25f), hand); }

const Rig& Rig::get(int model) {
    static const Rig rigs[kRigged] = {Rig(0), Rig(1), Rig(2), Rig(3), Rig(4), Rig(5), Rig(6), Rig(7)};
    return rigs[std::clamp(model, 0, kRigged - 1)];
}

Rig::Rig(int model) : model_(model) {
    const Asset a = findAsset(std::string("models/") + kModelNames[model] + ".omdl");
    loadSkinModel(a.data, a.size, m_);
    auto f = [&](const std::string& n) { return m_.find(n.c_str()); };
    hips_ = f("hips"); spine_ = f("spine"); chest_ = f("chest"); neck_ = f("neck"); head_ = f("head"); eyes_ = f("eyes"); jaw_ = f("jaw");
    for (int i = 0; i < 3; ++i) tail_[i] = f("tail" + std::to_string(i + 1));
    static const char* fn[4] = {"index", "middle", "pinky", "thumb"};
    for (int h = 0; h < 2; ++h) {
        const std::string s = h ? "_R" : "_L";
        shoulder_[h] = f("shoulder" + s); upper_[h] = f("upperarm" + s); fore_[h] = f("forearm" + s); hand_[h] = f("hand" + s);
        for (int i = 0; i < 4; ++i) for (int j = 0; j < 2; ++j) finger_[h][i][j] = f(std::string(fn[i]) + std::to_string(j + 1) + s);
        const vec3 fw = m_.bones[finger_[h][1][0]].tail - m_.bones[hand_[h]].head, th = m_.bones[finger_[h][0][0]].head - m_.bones[finger_[h][2][0]].head;
        handRest_[h] = basisFT(vec3(fw.x, 0, fw.z), th, h);
    }
    eye_ = m_.bones[eyes_].head;
    needle_ = model == MODEL_NEEDLE;
    if (needle_) {   // the right arm ends in a needle: its point is what goes where the hand is aimed
        const vec3 h = m_.bones[hand_[1]].head;
        for (const SkinVertex& v : m_.v) {
            int j = 0;
            for (int k = 1; k < 4; ++k) if (v.weights[k] > v.weights[j]) j = k;
            bool mine = false;
            for (int b = v.joints[j]; b >= 0; b = m_.bones[b].parent) mine |= b == hand_[1];
            if (mine && glm::length(v.pos - h) > glm::length(tip_)) tip_ = v.pos - h;
        }
        handRest_[1] = basisFT(tip_, m_.bones[finger_[1][0][0]].head - m_.bones[finger_[1][2][0]].head, 1);
    }
    front_ = 0;
    for (const SkinVertex& v : m_.v) if (std::fabs(v.pos.x - 0.07f) < 0.07f && std::fabs(v.pos.y - m_.bones[chest_].head.y) < 0.06f) front_ = std::max(front_, v.pos.z);
    crown_ = 0;
    for (const SkinVertex& v : m_.v) if (std::fabs(v.pos.x) < 0.06f && std::fabs(v.pos.z - m_.bones[head_].head.z) < 0.08f) crown_ = std::max(crown_, v.pos.y);
    for (int i = 0; i < bones(); ++i) {
        int p = PART_UPPER;
        for (int b = i; b >= 0; b = m_.bones[b].parent) {
            if (b == neck_ || b == head_) { p = PART_HEAD; break; }
            if (b == shoulder_[0]) { p = PART_ARM_L; break; }
            if (b == shoulder_[1]) { p = PART_ARM_R; break; }
            if (b == spine_) { p = PART_UPPER; break; }
            if (b == hips_) { p = PART_LOWER; break; }
        }
        part_[i] = p;
    }
}

void Rig::pose(const RigInput& in, RigPose& out) const {
    const float s = in.scale;
    auto rest = [&](int b) { return m_.bones[b].head; };
    const mat3 head(in.headRot);
    const mat3 body(glm::angleAxis(in.yaw, vec3(0, 1, 0)) * glm::angleAxis(in.lean, vec3(1, 0, 0)));
    const vec3 headPos = in.eye - head * ((rest(eyes_) - rest(head_)) * s);
    const vec3 neckPos = headPos + body * ((rest(neck_) - rest(head_)) * s);
    for (int i = 0; i < bones(); ++i) out.world[i] = make(neckPos + body * ((rest(i) - rest(neck_)) * s), body, s);
    // the neck shares the turn between chest and head
    const quat nq = glm::slerp(glm::quat_cast(body), glm::normalize(in.headRot), 0.45f);
    out.world[neck_] = make(neckPos, glm::mat3_cast(nq), s);
    out.world[head_] = make(headPos, head, s);
    out.world[eyes_] = make(in.eye, head, s);
    if (jaw_ >= 0) out.world[jaw_] = make(headPos + head * ((rest(jaw_) - rest(head_)) * s), head * mat3(glm::angleAxis(glm::radians(38.0f) * in.jaw, vec3(1, 0, 0))), s);
    // the tail lags behind
    if (tail_[0] >= 0) {
        vec3 p = vec3(out.world[hips_][3]) + body * ((rest(tail_[0]) - rest(hips_)) * s);
        for (int i = 0; i < 3; ++i) {
            const vec3 down = body * vec3(0, -1, 0), d = unit(down + in.tail * (0.35f * (i + 1)), down);
            const vec3 ax = glm::cross(down, d);
            const float a = std::asin(std::min(1.0f, glm::length(ax)));
            const mat3 r = (a > 1e-4f ? mat3(glm::angleAxis(a, unit(ax))) : mat3(1)) * body;
            out.world[tail_[i]] = make(p, r, s);
            if (i < 2) p += r * ((rest(tail_[i + 1]) - rest(tail_[i])) * s);
        }
    }
    // arms: two bones and a stretch
    for (int h = 0; h < 2; ++h) {
        const float side = h ? -1.0f : 1.0f;   // the left arm is on +x
        const vec3 ru = rest(upper_[h]), rf = rest(fore_[h]), rh = rest(hand_[h]);
        vec3 root = vec3(out.world[chest_][3]) + body * ((ru - rest(chest_)) * s);
        const mat3 hb = in.handBasis[h] * glm::transpose(handRest_[h]);
        const vec3 target = needle_ && h == 1 ? in.hand[h] - hb * (tip_ * s) : in.hand[h];
        const float l1 = glm::length(rf - ru) * s, l2 = glm::length(rh - rf) * s;
        vec3 d = target - root;
        float len = glm::length(d);
        // the shoulder reaches a little when the hand is far
        const float want = len - (l1 + l2) * 0.98f;
        if (want > 0) { root += unit(d) * std::min(want, 0.12f * s); d = target - root; len = glm::length(d); }
        const vec3 dir = unit(d, vec3(0, -1, 0));
        const float k = std::max(1.0f, len / ((l1 + l2) * 0.999f)), a = l1 * k, b = l2 * k;
        const float c = std::clamp(std::max(len, std::fabs(a - b) + 1e-3f), 1e-3f, a + b);
        const float x = (a * a - b * b + c * c) / (2 * c), y = std::sqrt(std::max(0.0f, a * a - x * x));
        const vec3 hint = body * vec3(side * 0.8f, -0.1f, -0.6f), pole = unit(hint - dir * glm::dot(hint, dir), body * vec3(side, 0, 0));
        const vec3 elbow = root + dir * x + pole * y;
        const vec3 rhint(side * 0.8f, -0.1f, -0.6f);
        out.world[shoulder_[h]] = make(vec3(out.world[chest_][3]) + body * ((rest(shoulder_[h]) - rest(chest_)) * s) + (root - (vec3(out.world[chest_][3]) + body * ((ru - rest(chest_)) * s))) * 0.6f, body, s);
        out.world[upper_[h]] = make(root, frame(elbow - root, pole) * glm::transpose(frame(rf - ru, rhint)), s);
        out.world[fore_[h]] = make(elbow, frame(target - elbow, pole) * glm::transpose(frame(rh - rf, rhint)), s);
        out.world[hand_[h]] = make(target, hb, s);
        const vec3 zr = handRest_[h][2], back = handRest_[h][1], tr = handRest_[h][0];
        for (int f = 0; f < 4; ++f) {
            const float base = f == 3 ? 30.0f : 55.0f, tip = f == 3 ? 30.0f : 75.0f;
            const vec3 axis = f == 3 ? unit(glm::cross(-tr, -back)) : unit(glm::cross(zr, -back));
            const int j0 = finger_[h][f][0], j1 = finger_[h][f][1];
            const mat3 r0 = hb * mat3(glm::angleAxis(glm::radians(base * in.curl[h]), axis)), r1 = r0 * mat3(glm::angleAxis(glm::radians(tip * in.curl[h]), axis));
            const vec3 p0 = target + hb * ((rest(j0) - rh) * s), p1 = p0 + r0 * ((rest(j1) - rest(j0)) * s);
            out.world[j0] = make(p0, r0, s);
            out.world[j1] = make(p1, r1, s);
        }
    }
}

vec3 Rig::tip(const RigPose& p, int h) const { return needle_ && h == 1 ? vec3(p.world[hand_[1]] * glm::vec4(tip_, 1)) : point(p, hand_[h]); }
mat4 Rig::badgeFrame(const RigPose& p) const { return p.world[chest_] * glm::translate(mat4(1), vec3(0.07f, 0, front_ - m_.bones[chest_].head.z + 0.004f)); }
Rig::Shell Rig::shell(bool head, float y0, float y1, int rings, int segs) const {
    Shell s;
    s.rings = rings;
    s.segs = segs;
    s.r.assign((size_t)rings * segs, 0);
    const vec3 o = m_.bones[head ? head_ : chest_].head;
    const float band = (y1 - y0) / (rings - 1);
    std::vector<vec3> mine;
    for (const SkinVertex& v : m_.v) {
        int j = 0;
        for (int k = 1; k < 4; ++k) if (v.weights[k] > v.weights[j]) j = k;
        const int part = part_[v.joints[j]];
        if (head ? part == PART_HEAD : (part == PART_UPPER || part == PART_LOWER)) mine.push_back(v.pos - o);
    }
    for (int i = 0; i < rings; ++i) {
        const float y = y0 + band * i;
        vec3 lo(9), hi(-9);
        for (const vec3& p : mine) if (std::fabs(p.y - y) < band) { lo = glm::min(lo, p); hi = glm::max(hi, p); }
        const vec3 c = hi.x < lo.x ? vec3(0, y, 0) : vec3(0, y, (lo.z + hi.z) / 2);
        s.mid.push_back(c);
        float* r = &s.r[(size_t)i * segs];
        for (const vec3& p : mine) {
            if (std::fabs(p.y - y) > band * 0.75f) continue;
            const float d = std::hypot(p.x, p.z - c.z), a = std::atan2(p.x, p.z - c.z) / 6.2831853f * segs;
            for (int k = -1; k <= 1; ++k) { const int q = ((int)std::floor(a + 0.5f) + k + 2 * segs) % segs; r[q] = std::max(r[q], d * (k ? 0.96f : 1.0f)); }
        }
        for (int pass = 0; pass < segs; ++pass) for (int q = 0; q < segs; ++q) if (r[q] <= 0) r[q] = std::max(r[(q + 1) % segs], r[(q + segs - 1) % segs]) * 0.97f;
    }
    return s;
}
vec3 Rig::wound(const RigPose& p, int part) const {
    switch (part) {
    case PART_HEAD: return vec3(p.world[neck_][3]);
    case PART_ARM_L: return vec3(p.world[upper_[0]][3]);
    case PART_ARM_R: return vec3(p.world[upper_[1]][3]);
    default: return vec3(p.world[spine_][3]);
    }
}
void Rig::droop(RigPose& p, const vec3& down, float k) const {
    const vec3 n = point(p, neck_), up = unit(point(p, head_) + vec3(p.world[head_][1]) * 0.1f - n), ax = glm::cross(up, down);
    const float s = glm::length(ax);
    if (s < 1e-3f) return;
    const mat4 r = glm::translate(mat4(1), n) * glm::mat4_cast(glm::angleAxis(std::min(0.9f, std::asin(std::min(1.0f, s))) * k, ax / s)) * glm::translate(mat4(1), -n);
    for (int b : {head_, eyes_, jaw_}) if (b >= 0) p.world[b] = r * p.world[b];
}
void Rig::pull(RigPose& p, int part, const vec3& d) const { for (int i = 0; i < bones(); ++i) if (part_[i] & part) p.world[i][3] += glm::vec4(d, 0); }
vec3 Rig::headTop(const RigPose& p) const { return vec3(hatFrame(p)[3]); }
mat4 Rig::hatFrame(const RigPose& p) const { return p.world[head_] * glm::translate(mat4(1), vec3(0, crown_, 0.0f) - vec3(0, m_.bones[head_].head.y, 0)); }

void Rig::skin(const RigPose& p, CharDraw& d, int keep, const mat4& move) const {
    for (int i = 0; i < bones(); ++i) {
        if (part_[i] & keep) {
            const vec3 h = m_.bones[i].head;
            mat4 m = p.world[i];
            m[3] = m * glm::vec4(-h, 1);
            d.joints[i] = move * m;
            continue;
        }
        // hidden: everything on this bone lands on the wound that borders what is drawn
        int cut = part_[i];
        if (!(keep & PART_UPPER)) cut = keep;   // a piece that came off has only one wound
        else if (cut == PART_UPPER) cut = (keep & PART_LOWER) ? PART_LOWER : keep & PART_ALL;
        const vec3 w = vec3(move * glm::vec4(wound(p, cut), 1));
        mat4 z(0.0f);
        z[3] = glm::vec4(w, 1);
        d.joints[i] = z;
    }
    for (int i = bones(); i < kMaxJoints; ++i) d.joints[i] = mat4(1);
    d.center = vec3(move * p.world[chest_][3]);
    d.model = model_;
    d.scale = glm::length(vec3(p.world[chest_][0]));
}

void Gait::update(float dt, const vec3& pos, float yaw, float scale, const std::function<float(const vec3&)>& floorAt) {
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), r(std::cos(yaw), 0, -std::sin(yaw));   // r = the model's left (+x)
    stepped = false;
    auto ideal = [&](int h, float ahead) {
        vec3 p = pos + r * ((h ? -0.36f : 0.36f) * scale) + f * (0.30f * scale) + vel * ahead;
        p.y = floorAt(p);
        return p;
    };
    if (!init) { for (int h = 0; h < 2; ++h) plant[h] = ideal(h, 0); prev = pos; init = true; }
    const vec3 v = dt > 1e-5f ? (pos - prev) / dt : vec3(0);
    vel = glm::mix(vel, glm::length(v) > 14 ? vec3(0) : v, std::min(1.0f, dt * 10));
    vel.y = 0;
    prev = pos;
    t += dt;
    const float sp = glm::length(vel), dur = std::clamp(0.42f * scale / (0.6f + sp * 0.35f), 0.10f, 0.42f);
    for (int h = 0; h < 2; ++h) {
        if (swing[h] >= 0) {
            swing[h] += dt / dur;
            to[h] = ideal(h, dur * 0.55f);
            if (swing[h] >= 1) { swing[h] = -1; plant[h] = to[h]; stepped = true; stepPos = plant[h]; last = h; }
            else {
                const float k = smooth01(swing[h]);
                plant[h] = glm::mix(from[h], to[h], k);
                plant[h].y += std::sin(k * 3.14159f) * (0.10f + 0.05f * std::min(sp, 4.0f)) * scale;
            }
        }
    }
    for (int k = 0; k < 2; ++k) {
        const int h = k ? last : 1 - last;
        if (swing[0] >= 0 || swing[1] >= 0) break;
        const float off = xzDist(plant[h], ideal(h, 0));
        if (off > (0.16f + 0.10f * std::min(sp, 5.0f)) * scale) { swing[h] = 0; from[h] = plant[h]; }
        if (off > 2.5f * scale) plant[h] = ideal(h, 0);
    }
    bob += dt * (1.5f + sp * 2.4f);
}

void Gait::apply(RigInput& in, const vec3& pos, float yaw, const vec3& look, float eyeH, float scale) const {
    const vec3 f(std::sin(yaw), 0, std::cos(yaw)), r(std::cos(yaw), 0, -std::sin(yaw));
    const float sp = std::min(1.0f, glm::length(vel) / 4.0f);
    in.scale = scale;
    in.yaw = yaw;
    in.lean = 0.12f + 0.4f * sp;
    in.eye = pos + f * (0.18f * scale) + vec3(0, eyeH * scale * (1.0f - 0.08f * sp) + std::sin(bob * 2) * (0.012f + 0.035f * sp) * scale, 0) + r * (std::sin(bob) * 0.03f * scale * (0.4f + sp));
    in.headRot = lookRot(look);
    for (int h = 0; h < 2; ++h) {
        in.hand[h] = plant[h] + vec3(0, 0.10f * scale, 0);
        const float up = swing[h] >= 0 ? std::sin(swing[h] * 3.14159f) : 0.0f;
        in.handBasis[h] = basisFT(f + vec3(0, -0.15f - 0.8f * up, 0), h ? r : -r, h);
        in.curl[h] = 0.1f + 0.5f * up;
    }
    in.tail = -vel * 0.25f + r * (std::sin(t * 2.1f) * 0.25f);
}

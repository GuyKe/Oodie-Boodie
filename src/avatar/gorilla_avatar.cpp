#include "gorilla_avatar.h"

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtx/quaternion.hpp>
#include <algorithm>
#include <cmath>
#include <functional>

namespace {
using glm::mat4;
using glm::vec3;

mat4 localMatrix(const GltfNode& n) { return glm::translate(mat4(1.0f), n.t) * glm::mat4_cast(n.r) * glm::scale(mat4(1.0f), n.s); }
vec3 safeNormalize(const vec3& v, const vec3& fallback) {
    float l = glm::length(v);
    return l > 1e-8f ? v / l : fallback;
}
}  // namespace

bool GorillaAvatar::init(const GltfSkinnedModel* m, const Params& p) {
    m_ = m;
    p_ = p;
    head_ = m->findNode("Head");
    const char* sides[2] = {"_L", "_R"};
    for (int s = 0; s < 2; ++s) {
        upper_[s] = m->findNode(std::string("UpperArm") + sides[s]);
        lower_[s] = m->findNode(std::string("LowerArm") + sides[s]);
        hand_[s] = m->findNode(std::string("Hand") + sides[s]);
        if (upper_[s] < 0 || lower_[s] < 0 || hand_[s] < 0) return false;
    }
    if (head_ < 0 || m->joints.size() > (size_t)kMaxJoints) return false;
    rest_.assign(m->nodes.size(), mat4(1.0f));
    std::vector<char> done(m->nodes.size(), 0);
    // nodes may be listed in any order: resolve parents first
    for (size_t pass = 0; pass < m->nodes.size(); ++pass) {
        bool progress = false;
        for (size_t i = 0; i < m->nodes.size(); ++i) {
            if (done[i]) continue;
            int par = m->nodes[i].parent;
            if (par >= 0 && !done[par]) continue;
            rest_[i] = (par >= 0 ? rest_[par] : mat4(1.0f)) * localMatrix(m->nodes[i]);
            done[i] = 1;
            progress = true;
        }
        if (!progress) break;
    }
    return true;
}

void GorillaAvatar::pose(const vec3& headWorld, const vec3& forward, const vec3 handsWorld[2], AvatarDraw& out, PoseInfo* info, const glm::quat* handRot) const {
    const GltfSkinnedModel& m = *m_;
    const float k = p_.scale;

    // ---- body placement: head joint under the camera, facing the head's horizontal forward ----
    vec3 f = safeNormalize(vec3(forward.x, 0, forward.z), vec3(0, 0, -1));
    float theta = std::atan2(f.x, f.z);  // the model faces +Z
    mat4 R = glm::rotate(mat4(1.0f), theta, vec3(0, 1, 0));
    const glm::quat bodyYaw = glm::angleAxis(theta, vec3(0, 1, 0));
    vec3 headRest = vec3(rest_[head_][3]);
    vec3 O = headWorld - vec3(R * glm::vec4(headRest * k, 0.0f)) - f * p_.backOffset;
    mat4 B = glm::translate(mat4(1.0f), O) * R * glm::scale(mat4(1.0f), vec3(k));
    mat4 Binv = glm::inverse(B);
    out.model = B;
    out.visible = true;

    // ---- arms (all maths in model space, before the uniform scale) ----
    std::vector<mat4> W(m.nodes.size());
    std::vector<char> have(m.nodes.size(), 0);
    for (int side = 0; side < 2; ++side) {
        const float sgn = side == 0 ? 1.0f : -1.0f;  // _L is at +x in model space
        vec3 S = vec3(rest_[upper_[side]][3]);       // shoulder
        vec3 target = vec3(Binv * glm::vec4(handsWorld[side], 1.0f));
        const vec3 tl = m.nodes[lower_[side]].t, th = m.nodes[hand_[side]].t;  // rest bone vectors (elbow, wrist)
        auto segU = [&](float s) { return vec3(tl.x, tl.y * s, tl.z); };       // upper-arm vector once stretched by s along y
        auto segL = [&](float s) { return vec3(th.x, th.y * s, th.z); };
        auto reach = [&](float s) { return glm::length(segU(s)) + glm::length(segL(s)); };

        vec3 toT = target - S;
        float d = glm::length(toT);
        float s = 1.0f;
        bool reached = true;
        if (d > reach(1.0f)) {
            if (d >= reach(p_.maxStretch)) {
                s = p_.maxStretch;
                reached = false;
                d = reach(s);  // clamp the target to what the arm can reach
            } else {
                float lo = 1.0f, hi = p_.maxStretch;
                for (int i = 0; i < 40; ++i) {
                    float mid = 0.5f * (lo + hi);
                    (reach(mid) < d ? lo : hi) = mid;
                }
                s = hi;
            }
        }
        vec3 dir = safeNormalize(toT, vec3(0, -1, 0));
        vec3 Tc = S + dir * d;
        float a = glm::length(segU(s)), b = glm::length(segL(s));
        // elbow by the law of cosines, bent toward a pole (out to the side, back, a little down)
        float x = (a * a - b * b + d * d) / (2.0f * std::max(d, 1e-5f));
        float h = std::sqrt(std::max(a * a - x * x, 0.0f));
        vec3 pole = glm::normalize(vec3(sgn * 0.6f, -0.4f, -0.7f));
        vec3 perp = safeNormalize(pole - dir * glm::dot(pole, dir), vec3(sgn, 0, 0));
        vec3 E = S + dir * x + perp * h;

        glm::quat Ru = glm::rotation(glm::normalize(segU(s)), safeNormalize(E - S, vec3(0, -1, 0)));
        glm::quat Rl = glm::rotation(glm::normalize(segL(s)), safeNormalize(Tc - E, vec3(0, -1, 0)));
        glm::quat Rh = Rl;  // hand orientation (model space); without a controller it just follows the forearm
        if (handRot) {
            // The rest hand hangs along -Y with the thumb toward +Z; a neutral grip points -Z with the thumb up (+Y).
            const glm::quat restToGrip = glm::quat_cast(glm::mat3(vec3(-1, 0, 0), vec3(0, 0, 1), vec3(0, 1, 0)));
            Rh = glm::normalize(glm::inverse(bodyYaw) * handRot[side] * glm::inverse(restToGrip));
            // twist of the hand relative to the forearm about the bone axis; the forearm takes half of it
            glm::quat rel = glm::inverse(Rl) * Rh;
            vec3 axis = glm::normalize(segL(1.0f));
            float proj = glm::dot(vec3(rel.x, rel.y, rel.z), axis);
            glm::quat tw = glm::normalize(glm::quat(rel.w, axis * proj));
            if (tw.w < 0) tw = -tw;
            Rl = Rl * glm::slerp(glm::quat(1, 0, 0, 0), tw, 0.5f);
        }
        mat4 Sc = glm::scale(mat4(1.0f), vec3(1.0f, s, 1.0f));
        W[upper_[side]] = glm::translate(mat4(1.0f), S) * glm::mat4_cast(Ru) * Sc;
        W[lower_[side]] = glm::translate(mat4(1.0f), E) * glm::mat4_cast(Rl) * Sc;
        W[hand_[side]] = glm::translate(mat4(1.0f), Tc) * glm::mat4_cast(Rh);  // hand and fingers keep their size
        have[upper_[side]] = have[lower_[side]] = have[hand_[side]] = 1;

        if (info) {
            info->stretch[side] = s;
            info->reached[side] = reached;
            info->handWorld[side] = vec3(B * glm::vec4(Tc, 1.0f));
            info->elbowWorld[side] = vec3(B * glm::vec4(E, 1.0f));
        }
    }

    // ---- everything else follows the rest hierarchy (fingers hang off the posed hands) ----
    std::function<void(int)> resolve = [&](int i) {
        if (have[i]) return;
        int par = m.nodes[i].parent;
        if (par >= 0) resolve(par);
        W[i] = (par >= 0 ? W[par] : mat4(1.0f)) * localMatrix(m.nodes[i]);
        have[i] = 1;
    };
    for (size_t i = 0; i < m.nodes.size(); ++i) resolve((int)i);

    for (size_t j = 0; j < m.joints.size(); ++j) out.joints[j] = W[m.joints[j]] * m.inverseBind[j];
}

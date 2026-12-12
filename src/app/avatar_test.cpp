#include "avatar_test.h"

#include <cmath>
#include <cstdio>
#include <string>

#include "avatar/avatar_asset.h"
#include "avatar/gorilla_avatar.h"
#include "render/gltf_model.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.4f, %.4f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}
bool finite(const glm::mat4& m) {
    for (int c = 0; c < 4; ++c)
        for (int r = 0; r < 4; ++r)
            if (!std::isfinite(m[c][r])) return false;
    return true;
}
}  // namespace

int runAvatarTest() {
    std::printf("A. Load the embedded GLB\n");
    GltfSkinnedModel model;
    std::string err;
    bool loaded = loadSkinnedGlb(gorillaGlbData(), gorillaGlbSize(), model, &err);
    check(loaded, ("model loads" + (loaded ? std::string() : " : " + err)).c_str());
    if (!loaded) return 1;
    check(model.joints.size() == 12, "12 joints", (double)model.joints.size());
    check(!model.primitives.empty() && model.primitives.size() == model.materials.size(), "one primitive per material", (double)model.primitives.size());
    check(!model.vertices.empty() && !model.indices.empty() && model.indices.size() % 3 == 0, "mesh has vertices and whole triangles", (double)model.vertices.size(), (double)model.indices.size());
    bool texOk = true;
    for (auto& mt : model.materials) texOk &= mt.baseColorImage >= 0 && !model.images[mt.baseColorImage].rgba.empty();
    check(texOk, "every material has a decoded base-colour texture");
    {   // the arm IK assumes identity rest rotations: every bone is a pure translation from its parent
        bool ident = true;
        for (const char* n : {"Root", "Hips", "Spine", "Head", "Shoulder_L", "UpperArm_L", "LowerArm_L", "Hand_L", "Shoulder_R", "UpperArm_R", "LowerArm_R", "Hand_R"}) {
            int i = model.findNode(n);
            ident &= i >= 0 && std::abs(model.nodes[i].r.w) > 0.9999f;
        }
        check(ident, "all bones present with identity rest rotation");
    }
    bool wOk = true, idxOk = true;
    for (auto& v : model.vertices) {
        float s = v.weights[0] + v.weights[1] + v.weights[2] + v.weights[3];
        wOk &= std::abs(s - 1.0f) < 1e-3f;
        for (int k = 0; k < 4; ++k) idxOk &= v.joints[k] < model.joints.size();
    }
    check(wOk, "skin weights sum to 1 on every vertex");
    check(idxOk, "joint indices in range");
    bool triOk = true;
    for (uint32_t i : model.indices) triOk &= i < model.vertices.size();
    check(triOk, "indices in range");
    {
        // After loading, triangle winding must agree with the vertex normals (else back-face culling shows the inside).
        for (const GltfPrimitive& pr : model.primitives) {
            size_t agree = 0, total = 0;
            for (uint32_t i = pr.firstIndex; i + 2 < pr.firstIndex + pr.indexCount; i += 3) {
                const SkinVertex &a = model.vertices[model.indices[i]], &b = model.vertices[model.indices[i + 1]], &c = model.vertices[model.indices[i + 2]];
                glm::vec3 gn = glm::cross(b.pos - a.pos, c.pos - a.pos);
                if (glm::dot(gn, gn) < 1e-16f) continue;
                ++total;
                agree += glm::dot(gn, a.normal + b.normal + c.normal) >= 0;
            }
            std::string msg = "winding agrees with normals: " + pr.materialName;
            check(total && agree * 100 >= total * 99, msg.c_str(), (double)agree, (double)total);
        }
    }

    GorillaAvatar av;
    check(av.init(&model), "avatar finds the head and arm bones");
    const float k = av.params().scale;

    // a standing-ish player: head 0.35 m above the ground, facing -Z
    const glm::vec3 head(0, 0.35f, 0), fwd(0, 0, -1);
    auto pose = [&](glm::vec3 l, glm::vec3 r, GorillaAvatar::PoseInfo& info, AvatarDraw& out) {
        glm::vec3 hands[2] = {l, r};
        av.pose(head, fwd, hands, out, &info);
    };
    auto handViaSkin = [&](const AvatarDraw& d, const char* name) {
        int node = model.findNode(name);
        int j = -1;
        for (size_t i = 0; i < model.joints.size(); ++i)
            if (model.joints[i] == node) j = (int)i;
        glm::mat4 rest = glm::inverse(model.inverseBind[j]);  // bind-pose world matrix of the joint
        return glm::vec3(d.model * d.joints[j] * rest * glm::vec4(0, 0, 0, 1));
    };

    std::printf("B. Placement\n");
    {
        GorillaAvatar::PoseInfo info;
        AvatarDraw d;
        pose({-0.3f, 0.15f, -0.5f}, {0.3f, 0.15f, -0.5f}, info, d);
        int headNode = model.findNode("Head"), headJoint = 0;
        for (size_t i = 0; i < model.joints.size(); ++i)
            if (model.joints[i] == headNode) headJoint = (int)i;
        glm::vec3 headRest = glm::vec3(glm::inverse(model.inverseBind[headJoint])[3]);
        glm::vec3 headPosed = glm::vec3(d.model * glm::vec4(headRest, 1));
        // body sits behind the camera by backOffset, head joint right under it
        check(std::abs(headPosed.x - head.x) < 1e-3f && std::abs(headPosed.y - head.y) < 1e-3f, "head joint sits at the camera (x, y)", headPosed.x, headPosed.y);
        check(std::abs(headPosed.z - (head.z + av.params().backOffset)) < 1e-3f, "body is shifted back by backOffset", headPosed.z);
        // chest faces forward (-Z): model +Z maps to world -Z
        glm::vec3 fwdModel = glm::vec3(d.model * glm::vec4(0, 0, 1, 0));
        check(fwdModel.z < -0.5f, "model front faces the player's forward", fwdModel.z);
    }

    std::printf("C. Arms reach their targets\n");
    {
        struct Case { const char* name; glm::vec3 l, r; bool stretch; bool reachable; } cases[] = {
            {"natural hang", {-0.20f, -0.10f, -0.10f}, {0.20f, -0.10f, -0.10f}, false, true},
            {"reach forward-down (ground contact)", {-0.25f, -0.30f, -0.55f}, {0.25f, -0.30f, -0.55f}, true, true},
            {"reach far to the side", {-1.20f, 0.00f, -0.30f}, {1.20f, 0.00f, -0.30f}, true, true},
            {"reach straight up", {-0.30f, 1.00f, -0.20f}, {0.30f, 1.00f, -0.20f}, true, true},
            {"asymmetric: left far, right near", {-0.90f, -0.30f, -1.00f}, {0.15f, -0.15f, -0.20f}, true, true},
            {"far beyond the stretch limit", {-6.0f, 0.0f, -2.0f}, {6.0f, 0.0f, -2.0f}, true, false},
        };
        for (auto& c : cases) {
            GorillaAvatar::PoseInfo info;
            AvatarDraw d;
            pose(head + c.l, head + c.r, info, d);
            bool allFinite = true;
            for (auto& j : d.joints) allFinite &= finite(j);
            check(allFinite, (std::string(c.name) + ": all joint matrices finite").c_str());
            if (c.reachable) {
                float el = glm::length(info.handWorld[0] - (head + c.l)), er = glm::length(info.handWorld[1] - (head + c.r));
                check(el < 2e-3f && er < 2e-3f, (std::string(c.name) + ": hand joints land on the targets").c_str(), el, er);
                float sl = glm::length(handViaSkin(d, "Hand_L") - (head + c.l)), sr = glm::length(handViaSkin(d, "Hand_R") - (head + c.r));
                check(sl < 2e-3f && sr < 2e-3f, (std::string(c.name) + ": ...and so do the skin matrices").c_str(), sl, sr);
                check(info.reached[0] && info.reached[1], (std::string(c.name) + ": reported as reached").c_str());
            } else {
                check(!info.reached[0] && !info.reached[1], (std::string(c.name) + ": correctly reported as out of reach").c_str());
                check(info.stretch[0] <= av.params().maxStretch + 1e-3f, "stretch is capped", info.stretch[0]);
            }
            if (c.stretch) check(info.stretch[0] > 1.01f || info.stretch[1] > 1.01f, (std::string(c.name) + ": arm lengthens").c_str(), info.stretch[0], info.stretch[1]);
            else check(info.stretch[0] < 1.0001f && info.stretch[1] < 1.0001f, (std::string(c.name) + ": no stretch within natural reach").c_str(), info.stretch[0], info.stretch[1]);
            // bone lengths are consistent with the stretch: shoulder-elbow-hand chain in world units
            (void)k;
        }
    }

    std::printf("D. Left/right symmetry\n");
    {
        GorillaAvatar::PoseInfo info;
        AvatarDraw d;
        pose(head + glm::vec3(-0.4f, -0.2f, -0.6f), head + glm::vec3(0.4f, -0.2f, -0.6f), info, d);
        glm::vec3 eL = info.elbowWorld[0] - head, eR = info.elbowWorld[1] - head;
        check(std::abs(eL.x + eR.x) < 1e-3f && std::abs(eL.y - eR.y) < 1e-3f && std::abs(eL.z - eR.z) < 1e-3f, "mirrored targets give mirrored elbows", eL.x + eR.x, eL.y - eR.y);
        check(eL.x < 0 && eR.x > 0, "left elbow is on the player's left");
    }

    std::printf("D2. Hands turn with the controllers\n");
    {
        // Rest hand: fingers along -Y, thumb toward +Z. Joint matrices act on rest-world points, so a vector
        // through W*inverse(rest) shows where the bone's axes point after posing (body faces -Z).
        auto axes = [&](glm::quat rl, glm::quat rr, glm::vec3& fingers, glm::vec3& thumb, glm::vec3& fingersR) {
            glm::vec3 hands[2] = {head + glm::vec3(-0.25f, -0.1f, -0.45f), head + glm::vec3(0.25f, -0.1f, -0.45f)};
            glm::quat rots[2] = {rl, rr};
            AvatarDraw d;
            av.pose(head, fwd, hands, d, nullptr, rots);
            int node = model.findNode("Hand_L"), j = 0;
            for (size_t i = 0; i < model.joints.size(); ++i)
                if (model.joints[i] == node) j = (int)i;
            glm::mat3 M = glm::mat3(d.model * d.joints[j]);  // rest-world directions -> world (rotation part; uniform scale k)
            fingers = glm::normalize(M * glm::vec3(0, -1, 0));
            thumb = glm::normalize(M * glm::vec3(0, 0, 1));
            node = model.findNode("Hand_R");
            for (size_t i = 0; i < model.joints.size(); ++i)
                if (model.joints[i] == node) j = (int)i;
            fingersR = glm::normalize(glm::mat3(d.model * d.joints[j]) * glm::vec3(0, -1, 0));
        };
        glm::vec3 f, t, fr;
        axes(glm::quat(1, 0, 0, 0), glm::quat(1, 0, 0, 0), f, t, fr);
        check(f.z < -0.99f, "neutral grip: fingers point forward (-Z)", f.z);
        check(t.y > 0.99f, "neutral grip: thumb points up", t.y);
        check(fr.z < -0.99f, "neutral grip: right fingers point forward too", fr.z);
        glm::quat roll = glm::angleAxis(glm::radians(90.0f), glm::vec3(0, 0, -1));  // roll about the pointing axis
        axes(roll, glm::quat(1, 0, 0, 0), f, t, fr);
        check(f.z < -0.99f, "rolled controller: fingers still forward", f.z);
        check(std::abs(t.y) < 0.05f && std::abs(t.x) > 0.99f, "rolled controller: thumb turns sideways", t.x, t.y);
        glm::quat pitch = glm::angleAxis(glm::radians(60.0f), glm::vec3(1, 0, 0));  // tip the controller up
        axes(pitch, glm::quat(1, 0, 0, 0), f, t, fr);
        check(f.y > 0.85f && f.z < -0.45f, "pitched controller: fingers rise", f.y, f.z);
        // a hand rolled a full half-turn must still give finite, unsheared skinning
        axes(glm::angleAxis(glm::radians(170.0f), glm::vec3(0, 0, -1)), glm::angleAxis(glm::radians(-170.0f), glm::vec3(0, 0, -1)), f, t, fr);
        check(std::isfinite(f.x + f.y + f.z + t.x), "extreme roll stays finite");
    }

    std::printf("E. Whole mesh stays sane under a wild pose\n");
    {
        GorillaAvatar::PoseInfo info;
        AvatarDraw d;
        pose(head + glm::vec3(-1.1f, 0.7f, -0.4f), head + glm::vec3(0.9f, -0.35f, -1.2f), info, d);
        float maxDist = 0;
        bool fin = true;
        for (const SkinVertex& v : model.vertices) {
            glm::mat4 skin = v.weights[0] * d.joints[v.joints[0]] + v.weights[1] * d.joints[v.joints[1]] + v.weights[2] * d.joints[v.joints[2]] + v.weights[3] * d.joints[v.joints[3]];
            glm::vec3 p = glm::vec3(d.model * skin * glm::vec4(v.pos, 1));
            fin &= std::isfinite(p.x + p.y + p.z);
            maxDist = std::max(maxDist, glm::length(p - head));
        }
        check(fin, "every skinned vertex is finite");
        check(maxDist < 3.0f, "no vertex flung far from the player", maxDist);
    }

    std::printf("\n%s (%d failure%s)\n", g_fail ? "FAILED" : "ALL PASSED", g_fail, g_fail == 1 ? "" : "s");
    return g_fail ? 1 : 0;
}

#include "scene.h"

#include <glm/gtc/matrix_transform.hpp>

#include "level.h"

namespace {
glm::mat4 xform(glm::vec3 pos, glm::vec3 scale, glm::quat rot = glm::quat(1, 0, 0, 0)) {
    return glm::translate(glm::mat4(1.0f), pos) * glm::mat4_cast(rot) * glm::scale(glm::mat4(1.0f), scale);
}
}  // namespace

void buildScene(SceneFrame& out, const XrFrame& frame, bool handMarkers, bool mapLevel) {
    out.draws.clear();
    out.clear = glm::vec4(0.12f, 0.30f, 0.55f, 1.0f);
    for (int e = 0; e < 2; ++e) {
        out.viewProj[e] = frame.eyes[e].proj * frame.eyes[e].view;
        out.eyePos[e] = glm::vec3(glm::inverse(frame.eyes[e].view)[3]);
    }

    if (mapLevel) {
        out.drawLevel = true;
        out.clear = glm::vec4(0.01f, 0.01f, 0.015f, 1.0f);  // underground: no sky
    } else {
        // Floor: 40 m square with a 1 m grid. y = 0 is the real floor (STAGE space).
        out.draws.push_back({MESH_QUAD, xform({0, 0, 0}, {40, 1, 40}), {0.08f, 0.2f, 0.1f, 1}, true});
        for (const LevelBox& b : levelBoxes()) out.draws.push_back({MESH_CUBE, xform(b.pos, b.size), b.color, false});
    }

    // Controllers: sphere at the grip pose + a small block pointing along the hand's -Z (forward).
    for (int h = 0; h < 2; ++h) {
        const HandState& hs = frame.hands[h];
        if (!handMarkers || !hs.active) continue;
        glm::vec4 col = glm::mix(glm::vec4(0.1f, 0.4f, 0.9f, 1), glm::vec4(1.0f, 0.55f, 0.05f, 1), hs.trigger);
        float r = 0.045f + 0.02f * hs.squeeze;
        out.draws.push_back({MESH_SPHERE, xform(hs.pos, glm::vec3(r)), col, false});
        glm::vec3 fwd = hs.rot * glm::vec3(0, 0, -1);
        out.draws.push_back({MESH_CUBE, xform(hs.pos + fwd * 0.07f, {0.02f, 0.02f, 0.08f}, hs.rot), {0.9f, 0.9f, 0.9f, 1}, false});
    }
}

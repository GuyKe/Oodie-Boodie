#include "scene.h"

#include <algorithm>
#include <cmath>

#include <glm/gtc/matrix_transform.hpp>

#include "level.h"
#include "map_build.h"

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
        const MapLayout& L = mapLayout();
        // Everything is underground: the clear colour is black, the chimney reads as a dark hole high above with light
        // beaming down, and the court is a cavern with a roof (no sky).
        out.clear = glm::vec4(0.01f, 0.01f, 0.015f, 1.0f);
        out.lights[0] = {{L.shaftCenter.x, L.shaftCenter.y, L.shaftCenter.z, -L.poolRadius}, {1.0f, 0.88f, 0.55f, 0.9f}};  // sunlight pool under the chimney
        out.lights[1] = {{L.courtCenter.x, L.courtCenter.y + 5.0f * kMapScale, L.courtCenter.z, 26.0f * kMapScale}, {0.6f, 0.95f, 0.65f, 1.0f}};  // a soft green glow in the court cavern
        out.lights[4] = {{L.room2Center.x, L.room2Center.y + 4.0f * kMapScale, L.room2Center.z, 20.0f * kMapScale}, {0.55f, 0.75f, 1.0f, 1.0f}};  // the second room: a cooler glow
        {   // the stone training room, or the bigger boss arena when you are in it
            const bool boss = out.eyePos[0].z > 0.5f * (L.arenaCenter.z + L.bossCenter.z);
            const glm::vec3 c = boss ? L.bossCenter : L.arenaCenter, h = boss ? L.bossHalf : L.arenaHalf;
            out.lights[5] = {{c.x, c.y + h.y * 1.6f, c.z, 1.9f * h.x}, boss ? glm::vec4(1.0f, 0.9f, 0.85f, 1.5f) : glm::vec4(1.0f, 0.95f, 0.85f, 1.2f)};
        }
        for (int i = 0; i < 2; ++i) {
            glm::vec3 p = tunnelPoint(0.2f + 0.3f * i) + glm::vec3(0, 3.0f * kMapScale, 0);
            out.lights[2 + i] = {{p.x, p.y, p.z, 13.0f * kMapScale}, {1.0f, 0.65f, 0.25f, 0.8f}};  // lanterns along the tunnel
        }
        if (out.eyePos[0].x > 255.0f) {  // in the lobby: the hub and its three wings, each with its own colour
            const LobbyLayout& LL = lobbyLayout();
            static const glm::vec4 cols[LobbyLayout::kRooms] = {{0.55f, 0.9f, 1.0f, 1.5f}, {1.0f, 0.7f, 0.9f, 1.3f}, {1.0f, 0.72f, 0.45f, 1.4f}, {0.75f, 0.6f, 1.0f, 1.3f}};
            static const float lift[LobbyLayout::kRooms] = {5.0f, 3.0f, 4.5f, 3.8f}, rad[LobbyLayout::kRooms] = {18.0f, 12.0f, 18.0f, 16.0f};
            for (int i = 0; i < LobbyLayout::kRooms; ++i) {
                const glm::vec3 c = 0.5f * (LL.min[i] + LL.max[i]);
                out.lights[i] = {{c.x, lift[i], c.z, rad[i]}, cols[i]};
            }
        } else if (out.eyePos[0].x > L.room2Center.x + L.room2Radius * 0.5f) {  // in the ruins: light the four nearest rooms, each with its own colour
            struct Zone { glm::vec4 color; float lift, radius; };
            static const Zone zones[MapLayout::kRuinRooms] = {
                {{1.0f, 0.78f, 0.95f, 0.95f}, 2.2f, 11.0f}, {{1.0f, 0.78f, 0.95f, 0.95f}, 2.2f, 11.0f}, {{1.0f, 0.95f, 0.6f, 1.1f}, 2.2f, 10.0f},
                {{1.0f, 0.62f, 0.4f, 1.05f}, 2.6f, 13.0f}, {{0.45f, 1.0f, 0.85f, 1.15f}, 3.0f, 16.0f}, {{1.0f, 0.82f, 0.4f, 1.2f}, 3.5f, 15.0f}, {{1.0f, 0.93f, 0.7f, 1.2f}, 2.6f, 12.0f},
                {{1.0f, 0.7f, 0.9f, 1.15f}, 3.0f, 16.0f}, {{0.55f, 0.75f, 1.0f, 1.25f}, 4.0f, 18.0f}};
            int order[MapLayout::kRuinRooms];
            for (int i = 0; i < MapLayout::kRuinRooms; ++i) order[i] = i;
            auto dist = [&](int i) { return std::fabs(out.eyePos[0].x - 0.5f * (L.ruinMin[i].x + L.ruinMax[i].x)); };
            std::sort(order, order + MapLayout::kRuinRooms, [&](int a, int b) { return dist(a) < dist(b); });
            for (int k = 0; k < 4; ++k) {
                const int i = order[k];
                const glm::vec3 c = 0.5f * (L.ruinMin[i] + L.ruinMax[i]);
                out.lights[k] = {{c.x, L.ruinMin[i].y + zones[i].lift, c.z, zones[i].radius}, zones[i].color};
            }
        }
        out.beamColor = glm::vec4(1.0f, 0.85f, 0.5f, 0.0f) * 0.10f;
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

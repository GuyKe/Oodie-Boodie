#include "world_decor.h"

#include "app/map_build.h"

#include <glm/gtc/matrix_transform.hpp>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <string>
#include <vector>

ScatterStats g_scatterStats;

void mapBounds(const GltfStaticModel& model, glm::vec3& lo, glm::vec3& hi) {
    lo = glm::vec3(1e9f);
    hi = glm::vec3(-1e9f);
    for (const StaticVertex& v : model.vertices) {
        lo = glm::min(lo, v.pos);
        hi = glm::max(hi, v.pos);
    }
}

namespace {
struct Rng {
    uint32_t s = 0x9e3779b9u;
    uint32_t next() { s ^= s << 13; s ^= s >> 17; s ^= s << 5; return s; }
    float f() { return (next() & 0xffffff) / 16777216.0f; }
    float range(float a, float b) { return a + (b - a) * f(); }
};

// A rectangular beam running from a to b.
void beam(DecorBuilder& b, const glm::vec3& a, const glm::vec3& c, float half, int color, bool collide = false) {
    glm::vec3 d = c - a;
    float len = glm::length(d);
    if (len < 1e-4f) return;
    glm::vec3 z = d / len;
    glm::vec3 ref = std::fabs(z.y) > 0.95f ? glm::vec3(1, 0, 0) : glm::vec3(0, 1, 0);
    glm::vec3 x = glm::normalize(glm::cross(ref, z));
    glm::vec3 y = glm::cross(z, x);
    glm::mat4 m(1);
    m[0] = glm::vec4(x, 0);
    m[1] = glm::vec4(y, 0);
    m[2] = glm::vec4(z, 0);
    m[3] = glm::vec4((a + c) * 0.5f, 1);
    b.boxM(m, {half, half, len * 0.5f}, color, false, collide);
}

struct Scatter {
    const CollisionWorld& w;
    DecorBuilder& b;
    Rng rng;
    std::vector<glm::vec3> lamps, arches, crates, signs;

    bool near(const std::vector<glm::vec3>& v, const glm::vec3& p, float r) const {
        for (const glm::vec3& q : v)
            if (glm::distance(q, p) < r) return true;
        return false;
    }
    bool cast(const glm::vec3& o, const glm::vec3& dir, float maxd, float radius, CastHit& h) const { return w.sphereCast(o, radius, dir, maxd, h); }
    float clear(const glm::vec3& o, const glm::vec3& dir, float maxd) const {
        CastHit h;
        return cast(o, dir, maxd, 0.08f, h) ? h.distance : maxd;
    }

    void lantern(const glm::vec3& ceil, float drop) {
        glm::vec3 top = ceil - glm::vec3(0, 0.02f, 0), bot = top - glm::vec3(0, drop, 0);
        b.box(top - glm::vec3(0, 0.03f, 0), {0.05f, 0.03f, 0.05f}, 0, DC_IRON);
        beam(b, top, bot, 0.012f, DC_IRON);
        for (float dx : {-0.09f, 0.09f})
            for (float dz : {-0.09f, 0.09f}) b.box(bot - glm::vec3(-dx, 0.1f, -dz), {0.012f, 0.12f, 0.012f}, 0, DC_IRON);
        b.box(bot - glm::vec3(0, 0.1f, 0), {0.075f, 0.1f, 0.075f}, 0, DC_AMBER, true);
        b.box(bot + glm::vec3(0, 0.03f, 0), {0.12f, 0.015f, 0.12f}, 0, DC_IRON);
        g_scatterStats.lanterns++;
        if (std::getenv("OODIE_SCATTER_LOG")) std::fprintf(stderr, "lamp %.1f,%.1f,%.1f\n", ceil.x, ceil.y, ceil.z);
    }

    // Timber frame across a tunnel: slanted posts from the floor to a beam that spans the walls at its own height.
    bool arch(const glm::vec3& fp, float ceilGap) {
        // find the cross axis: the direction pair with the smallest wall-to-wall span at chest height
        float bestSpan = 1e9f, bestAng = 0;
        glm::vec3 o = fp + glm::vec3(0, 0.5f, 0);
        for (int i = 0; i < 8; i++) {
            float a = glm::pi<float>() * i / 8.0f;
            glm::vec3 d(std::cos(a), 0, std::sin(a));
            float s = clear(o, d, 7.0f) + clear(o, -d, 7.0f);
            if (s < bestSpan) { bestSpan = s; bestAng = a; }
        }
        if (bestSpan > 9.5f) return false;
        glm::vec3 d(std::cos(bestAng), 0, std::sin(bestAng));
        float h = std::min(ceilGap - 0.5f, 3.8f);
        if (h < 2.0f) return false;
        glm::vec3 mid = fp + glm::vec3(0, h, 0);
        float l = clear(mid, d, 8.0f), r = clear(mid, -d, 8.0f);
        if (l >= 8.0f || r >= 8.0f) return false;
        glm::vec3 beamA = mid + d * (l + 0.12f), beamB = mid - d * (r + 0.12f);
        beam(b, beamA, beamB, 0.11f, DC_WOOD);
        glm::vec3 floorL = fp + d * (clear(o, d, 8.0f) - 0.05f) , floorR = fp - d * (clear(o, -d, 8.0f) - 0.05f);
        floorL.y = floorR.y = fp.y;
        beam(b, floorL, beamA - d * 0.15f, 0.1f, DC_WOOD_DARK);
        beam(b, floorR, beamB + d * 0.15f, 0.1f, DC_WOOD_DARK);
        // small brackets under the beam
        beam(b, mid + d * (l - 0.7f) - glm::vec3(0, 0.05f, 0), mid + d * (l - 0.1f) - glm::vec3(0, 0.55f, 0), 0.04f, DC_WOOD);
        beam(b, mid - d * (r - 0.7f) - glm::vec3(0, 0.05f, 0), mid - d * (r - 0.1f) - glm::vec3(0, 0.55f, 0), 0.04f, DC_WOOD);
        g_scatterStats.arches++;
        if (std::getenv("OODIE_SCATTER_LOG")) std::fprintf(stderr, "arch %.1f,%.1f,%.1f\n", fp.x, fp.y, fp.z);
        return true;
    }

    void cratePile(const glm::vec3& fp) {
        float yaw = rng.range(0, 6.28f);
        int n = 1 + (int)(rng.f() * 3.0f);
        float s = rng.range(0.25f, 0.4f);
        for (int i = 0; i < n; i++) {
            glm::vec3 c = fp + glm::vec3(rng.range(-0.2f, 0.2f) * (i > 0), s + 2 * s * (i / 2) , rng.range(-0.2f, 0.2f) * (i > 0));
            if (i == 2) c = fp + glm::vec3(0, 3 * s, 0);
            else if (i == 1) c = fp + glm::vec3(0.75f * s * 2.0f, s, 0.1f);
            else c = fp + glm::vec3(0, s, 0);
            glm::mat4 m = glm::translate(glm::mat4(1), fp) * glm::rotate(glm::mat4(1), yaw, glm::vec3(0, 1, 0)) * glm::translate(glm::mat4(1), c - fp);
            b.boxM(m, {s, s, s}, i == 1 ? DC_TAN : DC_WOOD, false, true);
            b.boxM(m * glm::translate(glm::mat4(1), glm::vec3(0, 0, 0)), {s * 1.02f, s * 0.12f, s * 1.02f}, DC_WOOD_DARK);
        }
        g_scatterStats.crates++;
        if (std::getenv("OODIE_SCATTER_LOG")) std::fprintf(stderr, "crate %.1f,%.1f,%.1f\n", fp.x, fp.y, fp.z);
    }

    void sign(const glm::vec3& fp, const glm::vec3& faceDir, const std::string& text, int color) {
        float yaw = std::atan2(faceDir.x, faceDir.z);  // board normal (+z locally) faces faceDir
        glm::mat4 m = glm::translate(glm::mat4(1), fp) * glm::rotate(glm::mat4(1), yaw, glm::vec3(0, 1, 0));
        float px = 0.026f, w = DecorBuilder::textWidth(text, px) * 0.5f + 0.1f;
        b.boxM(m * glm::translate(glm::mat4(1), glm::vec3(0, 0.7f, 0)), {0.05f, 0.7f, 0.04f}, DC_WOOD_DARK, false, true);
        b.boxM(m * glm::translate(glm::mat4(1), glm::vec3(0, 1.45f, 0.02f)), {w, 0.16f, 0.025f}, DC_BOARD);
        glm::vec3 right = glm::vec3(m * glm::vec4(1, 0, 0, 0)), n = glm::vec3(m * glm::vec4(0, 0, 1, 0));
        glm::vec3 c = fp + glm::vec3(0, 1.45f, 0) + n * 0.05f;
        b.textCentered(text, c, right, {0, 1, 0}, px, color, true);
        // back face too, so it reads from either side of the post
        b.textCentered(text, c - n * 0.1f, -right, {0, 1, 0}, px, color, true);
        g_scatterStats.signs++;
        if (std::getenv("OODIE_SCATTER_LOG")) std::fprintf(stderr, "sign %.1f,%.1f,%.1f face %.1f,%.1f\n", fp.x, fp.y, fp.z, faceDir.x, faceDir.z);
    }

    void run(const glm::vec3& lo, const glm::vec3& hi, const glm::vec3& spawn) {
        static const char* kSigns[] = {"DANGER", "WATCH HEAD", "DEEP SHAFT", "NO TAG BACKS", "KEEP OUT", "THIS WAY", "LOW ROOF", "TNT", "OODIE MINE"};
        static const int kSignCols[] = {DC_RED, DC_AMBER, DC_RED, DC_CYAN, DC_RED, DC_GREEN, DC_AMBER, DC_RED, DC_YELLOW};
        for (int tries = 0; tries < 5000; tries++) {
            if (g_scatterStats.lanterns >= 70 && g_scatterStats.arches >= 30 && g_scatterStats.crates >= 30 && g_scatterStats.signs >= 24) break;
            glm::vec3 p(rng.range(lo.x, hi.x), rng.range(lo.y, hi.y), rng.range(lo.z, hi.z));
            // keep away from the hand-built spawn tunnel
            if (p.x > spawn.x - 7.0f && p.x < spawn.x + 14.0f && p.z > spawn.z - 6.0f && p.z < spawn.z + 9.0f) continue;  // the spawn lobby
            if (glm::distance(glm::vec2(p.x, p.z), glm::vec2(mapLayout().shaftCenter.x, mapLayout().shaftCenter.z)) < mapLayout().poolRadius * 1.3f && p.y < 8.0f) continue;  // the flower patch
            if (glm::distance(glm::vec2(p.x, p.z), glm::vec2(mapLayout().courtCenter.x, mapLayout().courtCenter.z)) < mapLayout().courtRadius + 1.5f) continue;  // the grass court
            if (w.distance(p) < 1.0f) continue;  // not open space
            CastHit up, down;
            bool hasCeil = cast(p, {0, 1, 0}, 9.0f, 0.08f, up);
            bool hasFloor = cast(p, {0, -1, 0}, 9.0f, 0.08f, down);
            if (hasCeil && up.distance > 1.2f && up.distance < 5.0f && g_scatterStats.lanterns < 70 && !near(lamps, up.point, 7.0f) && up.normal.y < -0.5f) {
                lantern(up.point, rng.range(0.25f, 0.45f));
                lamps.push_back(up.point);
            }
            if (!hasFloor || down.normal.y < 0.88f) continue;
            glm::vec3 fp = down.point;
            float gap = hasCeil ? up.distance + down.distance : 9.0f;
            if (gap < 2.4f) continue;
            glm::vec3 o = fp + glm::vec3(0, 0.6f, 0);
            float open = 1e9f, longest = 0;
            glm::vec3 face(0, 0, 1);
            for (int i = 0; i < 8; i++) {
                float a = glm::two_pi<float>() * i / 8.0f;
                glm::vec3 d(std::cos(a), 0, std::sin(a));
                float c = clear(o, d, 8.0f);
                open = std::min(open, c);
                if (c > longest) { longest = c; face = d; }
            }
            if (g_scatterStats.arches < 30 && gap < 7.0f && !near(arches, fp, 9.0f) && arch(fp, hasCeil ? up.distance + down.distance : 6.0f)) {
                arches.push_back(fp);
                continue;
            }
            if (open > 1.4f && g_scatterStats.crates < 30 && !near(crates, fp, 12.0f) && !near(signs, fp, 3.0f)) {
                cratePile(fp);
                crates.push_back(fp);
            } else if (open > 1.0f && g_scatterStats.signs < 24 && !near(signs, fp, 10.0f) && !near(crates, fp, 3.0f)) {
                int k = (int)(rng.f() * 9.0f) % 9;
                sign(fp, face, kSigns[k], kSignCols[k]);
                signs.push_back(fp);
            }
        }
    }
};
}  // namespace

void buildWorldDecor(CollisionWorld& world, const glm::vec3& spawnFloor, const glm::vec3& lo, const glm::vec3& hi, Hub& hub, DecorMesh& out) {
    out.clear();
    g_scatterStats = ScatterStats();
    DecorBuilder b(&out);
    hub.build(world, spawnFloor, mapLayout().lobbyYaw, b);
    Scatter s{world, b, Rng(), {}, {}, {}, {}};
    for (int i = 0; i < 3; ++i) {  // lanterns above the tunnel's three lights
        glm::vec3 p = mapLayout().tunnelStart;
        p = tunnelPoint(0.2f + 0.3f * i);
        CastHit up;
        if (world.sphereCast(p + glm::vec3(0, 1.0f, 0), 0.08f, {0, 1, 0}, 9.0f, up)) s.lantern(up.point, 0.4f);
    }
    s.run(lo, hi, spawnFloor);
    world.setExtraMesh(b.collisionPositions(), b.collisionIndices());
}

void hatFrame(const glm::vec3& headWorld, const glm::vec3& forward, glm::vec3& top, float& yaw) {
    glm::vec3 f(forward.x, 0, forward.z);
    float l = glm::length(f);
    f = l > 1e-4f ? f / l : glm::vec3(0, 0, -1);
    yaw = std::atan2(f.x, f.z);
    top = headWorld + glm::vec3(0, 0.1f, 0) - f * 0.04f;
}

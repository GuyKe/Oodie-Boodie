// Static geometry of the five horror modes (the moving parts are drawn by Horror::buildDynamic in horror.cpp).
#include <algorithm>

#include "horror.h"
#include "horror_internal.h"

using namespace hz;
using glm::vec3;

namespace {
// a tiled floor of alternating quads lying on y = 0.002 (no collision, the slab below carries it)
void checker(DecorBuilder& b, const vec3& o, float x0, float x1, float z0, float z1, float tile, int c1, int c2) {
    int ix = 0;
    for (float x = x0; x < x1 - 0.001f; x += tile, ++ix) {
        int iz = 0;
        for (float z = z0; z < z1 - 0.001f; z += tile, ++iz) {
            if ((ix + iz) % 2) continue;
            const float xe = std::min(x + tile, x1), ze = std::min(z + tile, z1);
            b.quad(o + vec3(x, 0.003f, z), o + vec3(x, 0.003f, ze), o + vec3(xe, 0.003f, ze), o + vec3(xe, 0.003f, z), c2);
        }
    }
    (void)c1;
}
// a hanging lamp: a cord and a glowing bulb under a shade
void hangLamp(DecorBuilder& b, const vec3& p, float cord, int bulb) {
    b.box(p + vec3(0, cord * 0.5f, 0), {0.01f, cord * 0.5f, 0.01f}, 0, DC_IRON);
    b.box(p, {0.16f, 0.025f, 0.16f}, 0, DC_IRON);
    b.box(p + vec3(0, -0.06f, 0), {0.07f, 0.05f, 0.07f}, 0, bulb, true);
}
}  // namespace

// =====================================================================================================================
// 0. THE BACKROOMS
// =====================================================================================================================
void Horror::buildBackrooms(DecorBuilder& b) {
    const vec3 O = origin(H_BACKROOMS);
    const float half = kMazeN * kCell * 0.5f, t = 0.12f;
    slab(b, O, {-half - 0.4f, -0.3f, -half - 0.4f}, {half + 0.4f, 0.0f, half + 0.4f}, DC_WOOD);              // carpet
    slab(b, O, {-half - 0.4f, kMazeH, -half - 0.4f}, {half + 0.4f, kMazeH + 0.25f, half + 0.4f}, DC_CREAM);  // ceiling
    // the outer walls
    slab(b, O, {-half - t, 0, -half - t}, {half + t, kMazeH, -half + t}, DC_TAN);
    slab(b, O, {-half - t, 0, half - t}, {half + t, kMazeH, half + t}, DC_TAN);
    slab(b, O, {-half - t, 0, -half - t}, {-half + t, kMazeH, half + t}, DC_TAN);
    slab(b, O, {half - t, 0, -half - t}, {half + t, kMazeH, half + t}, DC_TAN);
    // the maze walls: a wall wherever two neighbouring cells are not joined
    for (int i = 0; i < kMazeN; ++i)
        for (int j = 0; j < kMazeN; ++j) {
            const vec3 c = mazeCell(i, j) - O;
            if (i < kMazeN - 1 && !openE_[i][j]) slab(b, O, {c.x + kCell * 0.5f - t, 0, c.z - kCell * 0.5f - t}, {c.x + kCell * 0.5f + t, kMazeH, c.z + kCell * 0.5f + t}, DC_TAN);
            if (j < kMazeN - 1 && !openS_[i][j]) slab(b, O, {c.x - kCell * 0.5f - t, 0, c.z + kCell * 0.5f - t}, {c.x + kCell * 0.5f + t, kMazeH, c.z + kCell * 0.5f + t}, DC_TAN);
        }
    // the baseboard stripe along every outer wall, and fluorescent panels over every other cell
    for (int i = 0; i < kMazeN; ++i)
        for (int j = 0; j < kMazeN; ++j) {
            if ((i + j) % 2) continue;
            const vec3 c = mazeCell(i, j) - O;
            b.box(O + vec3(c.x, kMazeH - 0.015f, c.z), {0.75f, 0.02f, 0.28f}, 0, DC_WHITE, true);
        }
    // scribbles on the outer walls
    const char* const words[6] = {"HELLO?", "IT SEES YOU", "NO EXIT HERE", "DONT RUN", "TURN BACK", "LEVEL 0"};
    for (int k = 0; k < 6; ++k) {
        const float x = -10.0f + 4.0f * k;
        wtext(b, words[k], O + vec3(x, 1.5f, -half + t + 0.01f), {0, 0, 1}, 0.07f, k % 2 ? DC_RUBY : DC_BLACK);
    }
    wtext(b, "HELP", O + vec3(half - t - 0.01f, 1.3f, 3.0f), {-1, 0, 0}, 0.1f, DC_RUBY);
    wtext(b, "THEY ARE HERE", O + vec3(-half + t + 0.01f, 1.4f, 5.0f), {1, 0, 0}, 0.06f, DC_RUBY);
    // the exit: a green door in the +z wall of the far corner cell
    const vec3 e = O + vec3(12.0f, 0, half);
    b.box(e + vec3(0, 1.1f, -t - 0.02f), {0.7f, 1.1f, 0.05f}, 0, DC_IRON);
    b.box(e + vec3(0, 1.1f, -t - 0.06f), {0.55f, 1.0f, 0.03f}, 0, DC_BLACK);
    wtext(b, "EXIT", e + vec3(0, 2.45f, -t - 0.11f), {0, 0, -1}, 0.07f, DC_GREEN);
    // a few "found objects": a lonely chair and an old crt on a table, so the maze is not only walls
    b.box(O + vec3(-6.0f, 0.45f, 2.0f), {0.22f, 0.02f, 0.22f}, 0, DC_WOOD_DARK, false, true);
    b.box(O + vec3(-6.0f, 0.2f, 2.0f), {0.02f, 0.2f, 0.02f}, 0, DC_WOOD_DARK);
    b.box(O + vec3(6.0f, 0.4f, -7.0f), {0.35f, 0.4f, 0.3f}, 0, DC_WOOD, false, true);
    b.box(O + vec3(6.0f, 0.95f, -7.0f), {0.22f, 0.18f, 0.2f}, 0, DC_IRON, false, true);
    b.box(O + vec3(6.0f, 0.95f, -6.79f), {0.17f, 0.13f, 0.01f}, 0, DC_MINT, true);
}

// =====================================================================================================================
// 1. THE WOODS
// =====================================================================================================================
void Horror::buildWoods(DecorBuilder& b) {
    const vec3 O = origin(H_WOODS);
    const float h = kWoodsHalf;
    slab(b, O, {-h - 1, -0.3f, -h - 1}, {h + 1, 0.0f, h + 1}, DC_WOOD_DARK);
    // the fence of grey planks
    for (int s = 0; s < 4; ++s) {
        const bool x = s < 2;
        const float sgn = (s % 2) ? 1.0f : -1.0f;
        if (x) longSlab(b, O, {-h, 0, sgn * h - 0.15f}, {h, 2.5f, sgn * h + 0.15f}, DC_STONE, 0);
        else longSlab(b, O, {sgn * h - 0.15f, 0, -h}, {sgn * h + 0.15f, 2.5f, h}, DC_STONE, 2);
    }
    for (float p = -h; p <= h; p += 4.0f) {
        b.box(O + vec3(p, 1.4f, -h + 0.2f), {0.12f, 1.4f, 0.12f}, 0, DC_WOOD_DARK);
        b.box(O + vec3(p, 1.4f, h - 0.2f), {0.12f, 1.4f, 0.12f}, 0, DC_WOOD_DARK);
        b.box(O + vec3(-h + 0.2f, 1.4f, p), {0.12f, 1.4f, 0.12f}, 0, DC_WOOD_DARK);
        b.box(O + vec3(h - 0.2f, 1.4f, p), {0.12f, 1.4f, 0.12f}, 0, DC_WOOD_DARK);
    }
    // the cabin around the last page: x 0..6, z -7.5..-2.5, door in the south wall
    const float ct = 0.15f, ch = 2.6f;
    slab(b, O, {0, 0, -7.5f - ct}, {6, ch, -7.5f + ct}, DC_WOOD);
    slab(b, O, {-ct, 0, -7.5f}, {ct, ch, -2.5f}, DC_WOOD);
    slab(b, O, {6 - ct, 0, -7.5f}, {6 + ct, ch, -2.5f}, DC_WOOD);
    slab(b, O, {0, 0, -2.5f - ct}, {2, ch, -2.5f + ct}, DC_WOOD);
    slab(b, O, {4, 0, -2.5f - ct}, {6, ch, -2.5f + ct}, DC_WOOD);
    slab(b, O, {2, 2.0f, -2.5f - ct}, {4, ch, -2.5f + ct}, DC_WOOD);
    slab(b, O, {-0.3f, ch, -7.8f}, {6.3f, ch + 0.2f, -2.2f}, DC_WOOD_DARK);
    wtext(b, "KEEP OUT", O + vec3(3.0f, 2.3f, -2.3f + 0.02f), {0, 0, 1}, 0.06f, DC_RUBY);
    b.box(O + vec3(1.2f, 0.4f, -6.8f), {0.6f, 0.4f, 0.35f}, 0, DC_BROWN, false, true);   // a table
    // trees
    Rng r{7};
    const glm::vec2 spawn2(0.0f, 24.0f);
    int made = 0;
    for (int tries = 0; tries < 400 && made < 74; ++tries) {
        const glm::vec2 p(r.range(-26.5f, 26.5f), r.range(-26.5f, 26.5f));
        if (glm::distance(p, spawn2) < 5.0f) continue;
        if (p.x > -2.0f && p.x < 8.0f && p.y > -9.5f && p.y < -1.0f) continue;   // the cabin
        bool near = false;
        for (int i = 0; i < kPages; ++i) near |= glm::distance(p, woodsPage(i)) < 2.5f;
        if (near) continue;
        ++made;
        const float hh = r.range(4.5f, 8.0f);
        const vec3 base = O + vec3(p.x, 0, p.y);
        b.box(base + vec3(0, hh * 0.5f, 0), {0.26f, hh * 0.5f, 0.26f}, r.range(0, 3), DC_WOOD_DARK, false, true);
        if (made % 4 == 0) {   // dead: two bare branches
            b.boxM(at(base + vec3(0.5f, hh * 0.7f, 0)) * glm::rotate(glm::mat4(1.0f), -0.9f, vec3(0, 0, 1)), {0.7f, 0.05f, 0.05f}, DC_WOOD_DARK);
            b.boxM(at(base + vec3(-0.45f, hh * 0.55f, 0.1f)) * glm::rotate(glm::mat4(1.0f), 0.8f, vec3(0, 0, 1)), {0.6f, 0.05f, 0.05f}, DC_WOOD_DARK);
        } else {
            b.pyramid(at(base + vec3(0, hh * 0.35f, 0)), {1.7f, 1.7f}, hh * 0.45f, DC_MOSS);
            b.pyramid(at(base + vec3(0, hh * 0.62f, 0)), {1.25f, 1.25f}, hh * 0.4f, DC_MOSS);
        }
    }
    // rocks and logs
    for (int k = 0; k < 18; ++k) {
        const glm::vec2 p(r.range(-26.0f, 26.0f), r.range(-26.0f, 26.0f));
        if (glm::distance(p, spawn2) < 4.0f || (p.x > -2.0f && p.x < 8.0f && p.y > -9.5f && p.y < -1.0f)) continue;
        if (k % 2) b.box(O + vec3(p.x, 0.25f, p.y), {r.range(0.3f, 0.6f), 0.25f, r.range(0.3f, 0.6f)}, r.range(0, 3), DC_STONE, false, true);
        else b.box(O + vec3(p.x, 0.2f, p.y), {1.2f, 0.2f, 0.2f}, r.range(0, 3), DC_WOOD_DARK, false, true);
    }
    // the page posts (the pages themselves are dynamic: they vanish when taken)
    for (int i = 0; i < kPages; ++i) {
        const glm::vec2 p = woodsPage(i);
        b.box(O + vec3(p.x, 0.85f, p.y), {0.05f, 0.85f, 0.05f}, 0, DC_WOOD);
        b.box(O + vec3(p.x, 1.5f, p.y), {0.17f, 0.22f, 0.012f}, 0, DC_WOOD_DARK);   // the board behind the page
    }
    // a signpost near the spawn
    b.box(O + vec3(2.0f, 0.8f, 21.0f), {0.05f, 0.8f, 0.05f}, 0, DC_WOOD);
    wtext(b, "6 PAGES", O + vec3(2.0f, 1.7f, 21.0f + 0.03f), {0, 0, 1}, 0.045f, DC_WHITE);
    b.box(O + vec3(2.0f, 1.7f, 21.0f), {0.4f, 0.17f, 0.012f}, 0, DC_WOOD_DARK);
}

// =====================================================================================================================
// 2. NIGHT SHIFT
// =====================================================================================================================
void Horror::buildNight(DecorBuilder& b) {
    const vec3 O = origin(H_NIGHT);
    const float X = kOfficeX, Z = kOfficeZ, H = kOfficeH, t = 0.15f;
    slab(b, O, {-kHallLen - t, -0.3f, -Z - t}, {kHallLen + t, 0, Z + t}, DC_IRON);   // one floor under all of it
    checker(b, O, -X, X, -Z, Z, 1.0f, DC_BLACK, DC_STONE);
    slab(b, O, {-kHallLen - t, H, -Z - t}, {kHallLen + t, H + 0.25f, Z + t}, DC_IRON);
    // office walls: north and south full, east and west with a door opening
    slab(b, O, {-X - t, 0, -Z - t}, {X + t, H, -Z + t}, DC_BRICK);
    slab(b, O, {-X - t, 0, Z - t}, {X + t, H, Z + t}, DC_BRICK);
    for (int s = 0; s < 2; ++s) {
        const float sx = s ? 1.0f : -1.0f;
        auto xs = [&](float a, float c) { return std::pair<float, float>(sx * a, sx * c); };
        const auto w = xs(X - t, X + t);
        const float lo = std::min(w.first, w.second), hi = std::max(w.first, w.second);
        slab(b, O, {lo, 0, -Z - t}, {hi, H, -kDoorHalf}, DC_BRICK);
        slab(b, O, {lo, 0, kDoorHalf}, {hi, H, Z + t}, DC_BRICK);
        slab(b, O, {lo, kDoorH, -kDoorHalf}, {hi, H, kDoorHalf}, DC_BRICK);
        // the hall: floor tiles, walls, the far wall with a stage curtain
        const float x0 = std::min(sx * X, sx * kHallLen), x1 = std::max(sx * X, sx * kHallLen);
        checker(b, O, x0, x1, -kHallHalf, kHallHalf, 1.0f, DC_BLACK, DC_STONE);
        slab(b, O, {x0, 0, -kHallHalf - t}, {x1, H, -kHallHalf}, DC_STONE);
        slab(b, O, {x0, 0, kHallHalf}, {x1, H, kHallHalf + t}, DC_STONE);
        slab(b, O, {sx > 0 ? kHallLen : -kHallLen - t, 0, -kHallHalf}, {sx > 0 ? kHallLen + t : -kHallLen, H, kHallHalf}, DC_RUBY);
        // the door frame
        slab(b, O, {sx * (X - 0.3f) - 0.04f, 0, -kDoorHalf - 0.1f}, {sx * (X - 0.3f) + 0.04f, kDoorH + 0.1f, -kDoorHalf}, DC_IRON, false);
        slab(b, O, {sx * (X - 0.3f) - 0.04f, 0, kDoorHalf}, {sx * (X - 0.3f) + 0.04f, kDoorH + 0.1f, kDoorHalf + 0.1f}, DC_IRON, false);
        // the control plate with two buttons (the LEDs are dynamic)
        b.box(O + vec3(sx * 3.88f, 1.25f, 1.6f), {0.05f, 0.42f, 0.16f}, 0, DC_IRON);
        wtext(b, "DOOR", O + vec3(sx * 3.82f, 1.78f, 1.6f), {-sx, 0, 0}, 0.018f, DC_WHITE);
        wtext(b, "LIGHT", O + vec3(sx * 3.82f, 0.74f, 1.6f), {-sx, 0, 0}, 0.018f, DC_WHITE);
        // hall dressing: party flags, a toppled chair
        for (int k = 0; k < 5; ++k)
            b.box(O + vec3(sx * (6.0f + 2.1f * k), 2.6f, 0), {0.2f, 0.2f, 0.01f}, 0.0f, (k + s) % 2 ? DC_PINK : DC_CYAN, true);
        b.box(O + vec3(sx * 9.0f, 0.3f, 1.0f), {0.2f, 0.3f, 0.2f}, 0.7f, DC_WOOD_DARK, false, true);
    }
    // the desk: a top, legs, a monitor with a screen that never loads, a fan, a pizza box
    b.box(O + vec3(0, 0.76f, -2.3f), {1.3f, 0.04f, 0.45f}, 0, DC_WOOD, false, true);
    b.box(O + vec3(-1.15f, 0.38f, -2.3f), {0.06f, 0.38f, 0.4f}, 0, DC_WOOD_DARK, false, true);
    b.box(O + vec3(1.15f, 0.38f, -2.3f), {0.06f, 0.38f, 0.4f}, 0, DC_WOOD_DARK, false, true);
    b.box(O + vec3(-0.3f, 1.08f, -2.45f), {0.34f, 0.26f, 0.04f}, 0, DC_IRON);
    b.box(O + vec3(-0.3f, 1.08f, -2.405f), {0.3f, 0.22f, 0.01f}, 0, DC_BLACK);
    wtext(b, "LOADING...", O + vec3(-0.3f, 1.08f, -2.39f), {0, 0, 1}, 0.012f, DC_GREEN);
    b.box(O + vec3(0.7f, 0.81f, -2.3f), {0.2f, 0.03f, 0.2f}, 0.3f, DC_CREAM);
    // posters
    wtext(b, "HAPPY PIZZA PLACE", O + vec3(0, 2.78f, -Z + t + 0.01f), {0, 0, 1}, 0.05f, DC_AMBER);
    wtext(b, "CELEBRATE!", O + vec3(-2.2f, 1.6f, -Z + t + 0.01f), {0, 0, 1}, 0.03f, DC_PINK);
    wtext(b, "PLEASE DONT", O + vec3(2.2f, 1.7f, -Z + t + 0.01f), {0, 0, 1}, 0.025f, DC_RUBY);
    wtext(b, "TOUCH THE ROBOTS", O + vec3(2.2f, 1.45f, -Z + t + 0.01f), {0, 0, 1}, 0.02f, DC_RUBY);
    wtext(b, "TODO: ADD MORE CAMERAS", O + vec3(0, 1.0f, Z - t - 0.01f), {0, 0, -1}, 0.03f, DC_WHITE);
    wtext(b, "STAY UNTIL 6 AM", O + vec3(0, 2.2f, Z - t - 0.01f), {0, 0, -1}, 0.05f, DC_RED);
    // the ceiling lamp over the desk
    hangLamp(b, O + vec3(0, 2.6f, -1.6f), 0.4f, DC_AMBER);
}

// =====================================================================================================================
// 3. THE BASEMENT
// =====================================================================================================================
void Horror::buildBasement(DecorBuilder& b) {
    const vec3 O = origin(H_BASEMENT);
    const float X = kBaseHalfX, t = 0.15f, H = kBaseH, C = kCorrHalf;
    slab(b, O, {-X - 0.5f, -0.3f, -kRoomDepth - 0.5f}, {X + 0.5f, 0, kRoomDepth + 0.5f}, DC_STONE);
    slab(b, O, {-X - 0.5f, H, -kRoomDepth - 0.5f}, {X + 0.5f, H + 0.25f, kRoomDepth + 0.5f}, DC_IRON);
    // the corridor walls, with a doorway to every room
    for (int side = 0; side < 2; ++side) {
        const float sz = side ? 1.0f : -1.0f;   // -1: north rooms, +1: south rooms
        const float z0 = std::min(sz * C, sz * (C + t)), z1 = std::max(sz * C, sz * (C + t));
        float x = -X;
        for (int k = 0; k < 3; ++k) {
            const float dc = roomCenterX(k);
            slab(b, O, {x, 0, z0}, {dc - 0.9f, H, z1}, DC_BRICK);
            slab(b, O, {dc - 0.9f, 2.2f, z0}, {dc + 0.9f, H, z1}, DC_BRICK);
            x = dc + 0.9f;
            // the room itself
            const float rx0 = dc - 4.5f, rx1 = dc + 4.5f;
            const float zf0 = std::min(sz * (C + t), sz * kRoomDepth), zf1 = std::max(sz * (C + t), sz * kRoomDepth);
            slab(b, O, {rx0 - t, 0, zf0}, {rx0, H, zf1}, DC_BRICK);
            slab(b, O, {rx1, 0, zf0}, {rx1 + t, H, zf1}, DC_BRICK);
            const float zw = sz * kRoomDepth;
            slab(b, O, {rx0 - t, 0, std::min(zw, zw + sz * t)}, {rx1 + t, H, std::max(zw, zw + sz * t)}, DC_BRICK);
        }
        slab(b, O, {x, 0, z0}, {X, H, z1}, DC_BRICK);
    }
    slab(b, O, {-X - t, 0, -C}, {-X, H, C}, DC_BRICK);   // west end
    slab(b, O, {X, 0, -C}, {X + t, H, C}, DC_IRON);      // east end: the exit door lives here
    // pipes along the corridor ceiling
    b.cylinder(at(O + vec3(0, 2.75f, -1.1f)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1)), 0.08f, X, 8, DC_IRON);
    b.cylinder(at(O + vec3(0, 2.75f, 1.1f)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(0, 0, 1)), 0.05f, X, 8, DC_WOOD_DARK);
    // bare bulbs
    for (int k = 0; k < 7; ++k) hangLamp(b, O + vec3(-18.0f + 6.0f * k, 2.65f, 0), 0.35f, k == 3 ? DC_RED : DC_AMBER);
    // clutter in the rooms: shelves on the far walls, crates, barrels
    Rng r{31};
    for (int side = 0; side < 2; ++side) {
        const float sz = side ? 1.0f : -1.0f;
        for (int k = 0; k < 3; ++k) {
            const float dc = roomCenterX(k);
            slab(b, O, {dc - 3.0f, 0, std::min(sz * (kRoomDepth - 0.9f), sz * (kRoomDepth - 0.3f))}, {dc + 3.0f, 0.06f, std::max(sz * (kRoomDepth - 0.9f), sz * (kRoomDepth - 0.3f))}, DC_WOOD_DARK, false);
            for (int s = 0; s < 3; ++s)
                slab(b, O, {dc - 3.0f, 0.4f + 0.6f * s, std::min(sz * (kRoomDepth - 0.9f), sz * (kRoomDepth - 0.3f))}, {dc + 3.0f, 0.46f + 0.6f * s, std::max(sz * (kRoomDepth - 0.9f), sz * (kRoomDepth - 0.3f))}, DC_WOOD, false);
            for (int u = 0; u < 2; ++u) {
                const float ux = dc + (u ? 2.6f : -2.6f);
                slab(b, O, {ux - 0.04f, 0, sz * (kRoomDepth - 0.9f) - 0.0f}, {ux + 0.04f, 1.9f, sz * (kRoomDepth - 0.3f)}, DC_WOOD_DARK, false);
            }
            for (int c = 0; c < 3; ++c) {   // crates stay off the middle line and the diagonals the keeper walks
                const float cx = dc + (r.next() < 0.5f ? -1.0f : 1.0f) * r.range(1.3f, 3.6f), cz = sz * r.range(2.4f, 3.7f);
                b.box(O + vec3(cx, 0.35f, cz), {0.35f, 0.35f, 0.35f}, r.range(0, 3), DC_WOOD, false, true);
            }
            b.cylinder(at(O + vec3(dc + r.range(-2.0f, 2.0f), 0.5f, sz * r.range(3.0f, 6.0f))), 0.3f, 0.5f, 8, DC_IRON, false);
        }
    }
    // writing on the walls
    wtext(b, "HE HEARS EVERYTHING", O + vec3(-9.5f, 1.7f, -C + 0.012f), {0, 0, 1}, 0.045f, DC_RUBY);
    wtext(b, "WALK SLOWLY", O + vec3(-10.0f, 1.5f, C - 0.012f), {0, 0, -1}, 0.06f, DC_RUBY);
    wtext(b, "FIND 3 FUSES", O + vec3(-X + 0.012f, 1.6f, 0), {1, 0, 0}, 0.05f, DC_WHITE);
    // the fuse box and the exit door at the east end
    b.box(O + vec3(17.0f, 1.35f, -C + 0.1f), {0.3f, 0.4f, 0.08f}, 0, DC_IRON);
    wtext(b, "FUSES", O + vec3(17.0f, 1.9f, -C + 0.2f), {0, 0, 1}, 0.03f, DC_AMBER);
    b.box(O + vec3(X - 0.1f, 1.1f, 0), {0.05f, 1.1f, 0.75f}, 0, DC_IRON);
    wtext(b, "EXIT", O + vec3(X - 0.16f, 2.5f, 0), {-1, 0, 0}, 0.08f, DC_GREEN);
}

// =====================================================================================================================
// 4. DON'T LOOK BACK
// =====================================================================================================================
void Horror::buildChase(DecorBuilder& b) {
    const vec3 O = origin(H_CHASE);
    const float W = kChaseHalf, H = kChaseH, z0 = kChaseEndZ, z1 = kChaseStart + 4.0f, t = 0.2f;
    longSlab(b, O, {-W - t, -0.3f, z0}, {W + t, 0, z1}, DC_STONE, 2);
    longSlab(b, O, {-W - t, H, z0}, {W + t, H + 0.25f, z1}, DC_IRON, 2);
    longSlab(b, O, {-W - t, 0, z0}, {-W, H, z1}, DC_BRICK, 2);
    longSlab(b, O, {W, 0, z0}, {W + t, H, z1}, DC_BRICK, 2);
    slab(b, O, {-W - t, 0, z1 - t}, {W + t, H, z1}, DC_BRICK);   // the dead end behind you
    slab(b, O, {-W - t, 0, z0}, {W + t, H, z0 + t}, DC_IRON);    // the exit wall
    // the barricades: planks across the corridor with one gap, alternating sides
    for (int k = 0; k < kObstacles; ++k) {
        const float z = obstacleZ(k), gap = obstacleGapX(k), gw = 1.2f;
        const float lo = gap < 0 ? gap + gw : -W, hi = gap < 0 ? W : gap - gw;
        slab(b, O, {lo, 0, z - 0.25f}, {hi, H - 0.1f, z + 0.25f}, DC_WOOD);
        for (int p = 0; p < 4; ++p) {   // planks nailed over it
            const float px = lo + (hi - lo) * (0.15f + 0.23f * p);
            b.boxM(at(O + vec3(px, 1.6f + 0.3f * (p % 2), z + 0.28f)) * glm::rotate(glm::mat4(1.0f), 0.5f * (p % 2 ? 1 : -1), vec3(0, 0, 1)), {0.08f, 1.2f, 0.03f}, DC_WOOD_DARK);
        }
        wtext(b, k % 3 == 0 ? "TURN BACK" : "RUN", O + vec3((lo + hi) * 0.5f, 3.0f, z + 0.27f), {0, 0, 1}, 0.07f, DC_RUBY);
        // hazard marks on the floor around the gap
        for (int s = 0; s < 4; ++s)
            b.quad(O + vec3(gap - gw + 0.6f * s, 0.004f, z - 0.3f), O + vec3(gap - gw + 0.6f * s, 0.004f, z + 0.3f), O + vec3(gap - gw + 0.6f * s + 0.3f, 0.004f, z + 0.3f), O + vec3(gap - gw + 0.6f * s + 0.3f, 0.004f, z - 0.3f), s % 2 ? DC_BLACK : DC_AMBER);
    }
    // a lamp every ten metres (a few are dead), blood-red arrows and RUN written on the floor
    for (float z = 20.0f; z > z0 + 6.0f; z -= 10.0f) {
        const bool dead = ((int)(z / 10.0f) % 3) == 0;
        hangLamp(b, O + vec3(0, H - 0.6f, z), 0.6f, dead ? DC_IRON : DC_AMBER);
    }
    for (float z = 4.0f; z > z0 + 8.0f; z -= 18.0f) {
        b.textCentered("RUN", O + vec3(0, 0.01f, z), {1, 0, 0}, {0, 0, -1}, 0.12f, DC_RUBY, true);   // flat on the floor, readable when you run toward -z
    }
    // pipes and rubble along the walls
    for (int s = 0; s < 2; ++s) {
        const float sx = s ? 1.0f : -1.0f;
        b.cylinder(at(O + vec3(sx * (W - 0.3f), 3.4f, (z0 + z1) * 0.5f)) * glm::rotate(glm::mat4(1.0f), kPi * 0.5f, vec3(1, 0, 0)), 0.1f, (z1 - z0) * 0.5f, 8, DC_IRON);
    }
    Rng r{99};
    for (int k = 0; k < 40; ++k) {
        const float z = r.range(z0 + 4.0f, z1 - 4.0f), sx = r.next() < 0.5f ? -1.0f : 1.0f;
        b.box(O + vec3(sx * (W - 0.25f), 0.12f, z), {0.2f, 0.12f, 0.25f}, r.range(0, 3), DC_STONE);
    }
    // the way out
    b.box(O + vec3(0, 1.4f, kChaseEndZ + t + 0.05f), {1.2f, 1.4f, 0.05f}, 0, DC_BLACK);
    wtext(b, "EXIT", O + vec3(0, 3.3f, kChaseEndZ + t + 0.03f), {0, 0, 1}, 0.14f, DC_GREEN);
    b.box(O + vec3(-1.4f, 1.4f, kChaseEndZ + t + 0.04f), {0.1f, 1.5f, 0.06f}, 0, DC_GREEN, true);
    b.box(O + vec3(1.4f, 1.4f, kChaseEndZ + t + 0.04f), {0.1f, 1.5f, 0.06f}, 0, DC_GREEN, true);
}

void Horror::collisionFromBuilder(const DecorBuilder& b) {
    colPos_ = b.collisionPositions();
    colIdx_ = b.collisionIndices();
}

void Horror::buildStatic(DecorMesh& out) {
    DecorBuilder b(&out);
    buildBackrooms(b);
    buildWoods(b);
    buildNight(b);
    buildBasement(b);
    buildChase(b);
    collisionFromBuilder(b);
    built_ = true;
    colDirty_ = true;
}

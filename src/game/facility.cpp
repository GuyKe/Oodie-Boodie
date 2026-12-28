// The main map: the safe zone (atrium, wardrobe, computer room, trade depot, game room) and the danger zone behind the airlock.
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

static void atrium(Map& m, int id) {
    Dresser d(m, id);
    Builder& b = m.b;
    Rng& g = m.rng;
    const vec3 c = d.r.mid();
    // the centrepiece: a holographic fruit over a planter you can climb
    d.at(c.x, c.z - 1, 2.6f, 0, [&] {
        b.lathe({0, 0, 0}, {{2.1f, 0}, {2.1f, 0.42f}, {2.2f, 0.45f}, {2.2f, 0.55f}, {1.75f, 0.55f}, {1.7f, 0.45f}, {0, 0.45f}}, 28, Mat(M_PANEL, vec3(0.9f, 0.88f, 0.84f), 0.05f, 1.4f));
        for (int i = 0; i < 3; ++i) { auto s = b.at({0, 0, 0}, i * 1.047f); b.cbox({0, 0.27f, 0}, {2.05f, 0.27f, 1.05f}); }
        b.cyl({0, 0.44f, 0}, {0, 0.47f, 0}, 1.7f, 1.7f, 24, Mat(M_SOIL, vec3(0.8f), 0, 1));
        for (int i = 0; i < 9; ++i) { const float a = i * 0.698f; auto s = b.at({std::cos(a) * 1.3f, 0.18f, std::sin(a) * 1.3f}, a); prop::plant(b, g); }
        b.solid({0, 1.0f, 0}, {0.42f, 0.6f, 0.42f}, Mat(M_METAL, vec3(0.45f, 0.5f, 0.55f), 0.6f), 0.05f);
        b.torus({0, 1.63f, 0}, Y, 0.42f, 0.035f, 24, 6, Glow({1.0f, 0.7f, 0.25f}, 4));
        b.decal({0, 2.5f, 0}, Z, -Y, 2.0f, 1.8f, D_CONE, {1.0f, 0.75f, 0.3f}, 0.35f, 1);
        b.decal({0, 2.5f, 0}, X, -Y, 2.0f, 1.8f, D_CONE, {1.0f, 0.75f, 0.3f}, 0.35f, 1);
        b.box({0, 3.3f, 0}, {1.75f, 0.52f, 0.05f}, Mat(M_PLAIN, vec3(0.05f, 0.055f, 0.06f), 0.2f), 0.03f);
        for (int i = -1; i <= 1; i += 2) { b.box({0, 3.3f + i * 0.53f, 0}, {1.8f, 0.035f, 0.08f}, Mat(M_GOLD, vec3(0.8f), 0.8f, 1), 0.012f); b.cyl({i * 1.6f, 3.8f, 0}, {i * 1.6f, d.R.h, 0}, 0.012f, 0.012f, 5, prop::Dark, false); }
        for (int k = 0; k < 2; ++k) { auto s = b.at({0, 0, 0}, k * 3.14159f); b.text("SAFE ZONE", {0, 3.45f, 0.06f}, X, Y, 0.34f, {1.0f, 0.75f, 0.3f}, 3); b.text(k ? "you made it back." : "the airlock is north. it is quiet out there.", {0, 3.12f, 0.06f}, X, Y, 0.085f, {1.0f, 0.9f, 0.7f}, 1.2f); b.text(k ? "the trade depot pays in coins." : "keep it that way.", {0, 2.97f, 0.06f}, X, Y, 0.085f, {1.0f, 0.9f, 0.7f}, 1.2f); }
    });
    m.lampAt({c.x, 2.2f, c.z - 1}, {1.0f, 0.75f, 0.35f}, 2.2f, 9, 0.4f);
    // balconies with railings on both long sides
    for (int s = -1; s <= 1; s += 2) {
        const float x = s < 0 ? d.r.x0 + 1.5f : d.r.x1 - 1.5f;
        auto q = b.at({x, 0, c.z}, s * 1.5707963f);
        const float w = d.r.d() - 0.5f;
        b.solid({0, 3.6f, 0}, {w / 2, 0.1f, 1.25f}, Mat(M_TREAD, vec3(0.7f), 0.4f, 1), 0.02f);
        b.box({0, 3.6f, -1.27f}, {w / 2, 0.14f, 0.03f}, Mat(M_PLAIN, {0.95f, 0.62f, 0.15f}), 0.01f);
        { auto h = b.at({0, 3.7f, -1.2f}); prop::railing(b, w); }
        for (float t = -w / 2 + 2; t < w / 2; t += 4.0f) { auto h = b.at({t, 3.7f, 0.75f}, 3.14159f); if (g.chance(0.5f)) prop::plant(b, g); else prop::bench(b, 1.4f); }
        for (float t = -w / 2 + 3; t < w / 2; t += 5.0f) m.lamps.push_back({vec3(b.xf * glm::vec4(t, 3.3f, 0, 1)), {1.0f, 0.9f, 0.75f}, 1.4f, 7, {0, -1, 0}, -1, 0.2f});
        for (float t = -w / 2 + 3; t < w / 2; t += 5.0f) b.cyl({t, 3.47f, 0}, {t, 3.51f, 0}, 0.16f, 0.16f, 14, Glow({1.0f, 0.95f, 0.85f}, 4));
    }
    // crates to climb up by
    d.at(d.r.x0 + 2.6f, d.r.z0 + 2.2f, 1.0f, 0.1f, [&] { prop::crate(b, 1.3f, g); { auto s = b.at({0.1f, 1.3f, 0}, 0.3f); prop::crate(b, 1.0f, g); } });
    d.at(d.r.x1 - 2.6f, d.r.z1 - 2.2f, 1.0f, 0.2f, [&] { prop::crate(b, 1.3f, g); { auto s = b.at({0, 1.3f, 0}, -0.2f); prop::crate(b, 1.0f, g); } });
    d.at(c.x - 5.2f, c.z + 5.4f, 1.8f, 0.0f, [&] { prop::rug(b, 3.4f, 2.8f, {0.7f, 0.35f, 0.12f}, {0.85f, 0.75f, 0.55f}); { auto s = b.at({0, 0, 0.9f}, 3.14159f); prop::sofa(b, 2.2f, {0.2f, 0.42f, 0.45f}); } { auto s = b.at({0, 0, -0.3f}); b.solid({0, 0.2f, 0}, {0.5f, 0.2f, 0.3f}, prop::Wood, 0.02f); auto p = b.at({0.2f, 0.4f, 0}); prop::plushie(b, {0.6f, 0.4f, 0.2f}, 0.3f, g); } });
    d.at(c.x + 5.2f, c.z + 5.4f, 1.8f, 0.0f, [&] { prop::rug(b, 3.4f, 2.8f, {0.15f, 0.35f, 0.4f}, {0.8f, 0.78f, 0.7f}); { auto s = b.at({0, 0, 0.9f}, 3.14159f); prop::sofa(b, 2.2f, {0.72f, 0.4f, 0.16f}); } });
    d.wall(S_, 3.2f, 0.5f, 0.42f, [&] { prop::vending(b, {0.9f, 0.6f, 0.1f}, "NANA POP"); });
    d.wall(S_, 4.3f, 0.5f, 0.42f, [&] { prop::vending(b, {0.15f, 0.55f, 0.35f}, "LEAF JUICE"); });
    d.wall(S_, d.len(S_) - 6.0f, 1.2f, 0, [&] { prop::board(b, 2.4f, 1.6f, "HOW TO STAY ALIVE", {"1. The Husk is blind. It hunts by sound.", "2. The Plush is deaf. It moves when unseen.", "3. Stare the Plush down, keep the lamp on it.", "4. Fear makes you breathe loud. Find light.", "5. Loot is coins. Fuses are the way out."}); }, 1.9f);
    d.wall(N_, 3.8f, 1.2f, 0, [&] { prop::board(b, 2.2f, 1.6f, "UPDATE LOG", {"- THE NIGHTS: fuses, lever, run", "- THE PLUSH got out of the toy line", "- Lamps need batteries now", "- Gear at the trade depot", "- Do not read what is on the walls"}); }, 1.9f);
    d.poster(N_, d.len(N_) - 3.8f, 1.9f, D_POSTER_HEAR, 1.4f);
    d.poster(N_, d.len(N_) - 5.6f, 1.9f, D_POSTER_QUIET, 1.1f);
    // big hanging banners
    for (int s = -1; s <= 1; s += 2) { auto q = b.at({c.x + s * 4.5f, d.R.h - 0.35f, d.r.z1 - 0.32f}, 3.14159f); b.box({0, -1.4f, 0}, {0.8f, 1.35f, 0.015f}, Mat(M_FABRIC, s < 0 ? vec3(0.85f, 0.5f, 0.12f) : vec3(0.12f, 0.4f, 0.45f), 0, 0.5f), 0.008f); b.decal({0, -1.2f, 0.018f}, Z, Y, 1.3f, 1.3f, s < 0 ? D_POSTER_FRUIT : D_POSTER_GEMS); b.tube({{-0.85f, -0.03f, 0}, {0.85f, -0.03f, 0}}, 0.025f, 6, prop::Steel); }
    b.text("AIRLOCK", {50, 4.35f, d.r.z0 + 0.215f}, X, Y, 0.3f, {1.0f, 0.4f, 0.2f}, 2.5f);
    b.text("DANGER ZONE BEYOND THIS POINT", {50, 4.05f, d.r.z0 + 0.215f}, X, Y, 0.1f, {1.0f, 0.7f, 0.5f}, 1.5f);
    // painted guide lines from the middle to every door
    struct Way { float x0, z0, x1, z1; vec3 col; const char* name; };
    const Way ways[5] = {{c.x - 2.6f, 69, d.r.x0 + 0.4f, 69, {0.75f, 0.2f, 0.32f}, "WARDROBE"}, {c.x + 2.6f, 68, d.r.x1 - 0.4f, 68, {0.25f, 0.55f, 0.3f}, "TRADE DEPOT"}, {c.x - 2.2f, 79, d.r.x0 + 0.4f, 79, {0.15f, 0.45f, 0.75f}, "COMPUTER ROOM"}, {c.x + 2.2f, 78, d.r.x1 - 0.4f, 78, {0.5f, 0.2f, 0.65f}, "GAME ROOM"}, {c.x, 68.2f, c.x, d.r.z0 + 0.4f, {0.8f, 0.35f, 0.08f}, "AIRLOCK"}};
    for (const Way& w : ways) {
        const bool ax = w.z0 == w.z1;
        const vec3 a(w.x0, 0.004f, w.z0), e(w.x1, 0.004f, w.z1), mid = (a + e) * 0.5f, h = glm::abs(e - a) * 0.5f;
        for (int k = -1; k <= 1; k += 2) b.box(mid + (ax ? Z : X) * (k * 0.42f), ax ? vec3(h.x, 0.003f, 0.05f) : vec3(0.05f, 0.003f, h.z), Mat(M_PLAIN, w.col), 0);
        const vec3 dir = glm::normalize(e - a), right = ax ? (dir.x > 0 ? X : X) : X;
        b.text(w.name, mid + Y * 0.006f, right, -Z, ax ? 0.24f : 0.16f, w.col, 0, 0, true);
        for (float t = 0.6f; t < glm::length(e - a) - 0.3f; t += 1.0f) {
            if (std::fabs(t - glm::length(e - a) / 2) < (ax ? 1.5f : 0.5f)) continue;
            const vec3 q = a + dir * t, sd = glm::cross(Y, dir);
            for (int k = -1; k <= 1; k += 2) { auto sc = b.at(q + sd * (k * 0.11f), std::atan2(dir.x, dir.z) - k * 0.78f); b.box({0, 0, 0}, {0.035f, 0.003f, 0.17f}, Mat(M_PLAIN, w.col), 0); }
        }
    }
    // four columns with screens, benches and planters around them
    static const char* tips[4][3] = {{"IT IS BLIND", "but it hears every slap", "place your hands softly"}, {"THROW THINGS", "a loud rock over there", "beats a quiet ape over here"}, {"CLIMB", "both hands on two walls", "it climbs too. slower."}, {"SELL", "gold 40   ruby 60   diamond 120", "the trade depot never sleeps"}};
    for (int i = 0; i < 4; ++i) {
        const float x = c.x + (i % 2 ? 5.6f : -5.6f), z = c.z + (i < 2 ? -4.6f : 1.6f);
        d.at(x, z, 0.9f, 0, [&] {
            b.solid({0, d.R.h / 2, 0}, {0.32f, d.R.h / 2, 0.32f}, Mat(M_PANEL, vec3(0.62f, 0.66f, 0.68f), 0.1f, 2.2f), 0.04f);
            b.solid({0, 0.3f, 0}, {0.42f, 0.3f, 0.42f}, Mat(M_HAZARD, vec3(0.95f), 0, 1.0f), 0.03f);
            b.box({0, d.R.h - 0.25f, 0}, {0.5f, 0.12f, 0.5f}, Mat(M_METAL, vec3(0.5f), 0.5f), 0.03f);
            b.torus({0, 2.62f, 0}, Y, 0.47f, 0.02f, 4, 5, Glow({1.0f, 0.7f, 0.3f}, 3));
            const vec3 col = i == 0 ? vec3(0.4f, 0.85f, 1.0f) : i == 1 ? vec3(1.0f, 0.7f, 0.3f) : i == 2 ? vec3(0.5f, 1.0f, 0.6f) : vec3(1.0f, 0.85f, 0.35f);
            for (int k = 0; k < 4; ++k) {
                auto s = b.at({0, 0, 0}, k * 1.5707963f);
                if (k % 2 == 0) {
                    b.box({0, 1.95f, 0.38f}, {0.62f, 0.4f, 0.05f}, Mat(M_PLAIN, vec3(0.06f)), 0.02f);
                    b.box({0, 1.95f, 0.432f}, {0.56f, 0.34f, 0.004f}, Mat(M_PLAIN, col * 0.2f, 0, 1, 0.5f), 0);
                    b.text(tips[i][0], {0, 2.08f, 0.44f}, X, Y, 0.12f, col, 1.6f);
                    b.text(tips[i][1], {0, 1.9f, 0.44f}, X, Y, 0.052f, vec3(0.95f), 1);
                    b.text(tips[i][2], {0, 1.78f, 0.44f}, X, Y, 0.052f, vec3(0.95f), 1);
                } else { auto q = b.at({0, 0, 0.78f}); prop::bench(b, 1.3f); }
            }
        });
    }
    // the checkpoint in front of the airlock
    for (int i = -1; i <= 1; i += 2) {
        d.at(c.x + i * 3.0f, d.r.z0 + 3.0f, 0.9f, i * 0.25f, [&] { prop::barrier(b); });
        d.at(c.x + i * 4.4f, d.r.z0 + 2.4f, 0.7f, 0, [&] { prop::sandbags(b, g); });
        auto q = b.at({c.x + i * 2.0f, 0, d.r.z0 + 0.8f});
        b.solid({0, 1.15f, 0}, {0.16f, 1.15f, 0.2f}, Mat(M_PANEL, vec3(0.42f, 0.46f, 0.5f), 0.2f, 1), 0.03f);
        for (int k = 0; k < 5; ++k) b.box({0, 0.5f + k * 0.36f, 0.205f}, {0.09f, 0.03f, 0.006f}, Glow(k % 2 ? vec3(1, 0.35f, 0.1f) : vec3(1, 0.8f, 0.3f), 3), 0.004f);
    }
    d.wall(E_, 14.6f, 1.3f, 0.45f, [&] { prop::counter(b, 2.4f, Mat(M_WOOD, vec3(0.8f), 0, 1)); auto q = b.at({-0.5f, 0.94f, 0}); prop::monitor(b, {0.3f, 0.7f, 1.0f}); auto q2 = b.at({0.8f, 0.94f, 0.05f}); prop::plushie(b, {0.35f, 0.5f, 0.7f}, 0.32f, g); });
    d.wall(W_, 12.4f, 1.1f, 0.26f, [&] { prop::lockers(b, 5, {0.3f, 0.5f, 0.55f}, g); });
    d.many(5, 0.35f, [&] { prop::plant(b, g); }, true);
    d.many(2, 0.35f, [&] { prop::bin(b, {0.25f, 0.45f, 0.4f}); }, true);
    m.mark("spawn", {c.x, 0, c.z + 7.5f}, 3.14159f);
    m.mark("mission", {47.0f, 1.35f, 75.0f}, 0.58f);
    d.taken.push_back({47.0f, 75.0f, 1.0f, 0});
}

static void wardrobe(Map& m, int id) {
    Dresser d(m, id);
    Builder& b = m.b;
    Rng& g = m.rng;
    const Rect& r = d.r;
    // the mirror wall is west; a frame of bulbs around it
    {
        auto s = b.at({r.x0 + kWall, m.mirror.center.y, m.mirror.center.z}, 1.5707963f);
        const float w = m.mirror.halfW, h = m.mirror.halfH;
        const Mat gold(M_GOLD, vec3(0.9f), 0.8f, 0.8f);
        for (int i = -1; i <= 1; i += 2) { b.box({i * (w + 0.07f), 0, 0.03f}, {0.08f, h + 0.14f, 0.05f}, gold, 0.02f); b.box({0, i * (h + 0.07f), 0.03f}, {w, 0.08f, 0.05f}, gold, 0.02f); }
        for (float t = -h; t <= h + 0.01f; t += 0.38f) for (int i = -1; i <= 1; i += 2) b.sphere({i * (w + 0.07f), t, 0.09f}, vec3(0.045f), Glow({1.0f, 0.88f, 0.65f}, 5), 6, 8);
        for (float t = -w; t <= w + 0.01f; t += 0.45f) b.sphere({t, h + 0.07f, 0.09f}, vec3(0.045f), Glow({1.0f, 0.88f, 0.65f}, 5), 6, 8);
    }
    for (int i = -1; i <= 1; i += 2) m.lampAt({r.x0 + 0.7f, 2.0f, m.mirror.center.z + i * 2.3f}, {1.0f, 0.85f, 0.62f}, 1.8f, 7, 0.3f);
    d.at(r.x0 + 3.0f, m.mirror.center.z, 1.2f, 1.5707963f, [&] { prop::rug(b, 4.2f, 2.0f, {0.45f, 0.1f, 0.2f}, {0.85f, 0.7f, 0.4f}); });
    // six hat stands under spotlights; the hats themselves are drawn by the game
    for (int i = 0; i < 6; ++i) {
        const float x = r.x0 + 3.2f + i * 1.65f;
        d.at(x, r.z0 + 1.5f, 0.45f, 0, [&] { prop::hatStand(b); });
        m.mark("hat", {x, 0.86f, r.z0 + 1.5f}, 0);
        m.spotAt({x, d.R.h - 0.35f, r.z0 + 2.6f}, {0, -1, -0.38f}, 0.9f, {1.0f, 0.9f, 0.72f}, 3, 7);
    }
    { auto s = b.at({r.x0 + 7.3f, d.R.h - 0.1f, r.z0 + 2.6f}, 3.14159f); prop::spotRig(b, 9.5f); }
    m.mark("wardrobe", {r.x0 + 3.9f, 1.55f, r.z1 - 0.30f}, 3.14159f);
    d.taken.push_back({r.x0 + 3.9f, r.z1 - 0.7f, 1.5f, 0});
    m.mark("monsters", {r.x1 - 0.28f, 1.55f, r.z0 + 3.4f}, -1.5707963f);
    d.taken.push_back({r.x0 + 1.4f, m.mirror.center.z, 1.9f, 0});
    d.at(r.x0 + 5.6f, r.mid().z + 0.4f, 1.0f, 1.5707963f, [&] { prop::sofa(b, 1.6f, {0.5f, 0.14f, 0.22f}); });
    for (int i = 0; i < 3; ++i) {   // mannequins showing the three furs are drawn by the game
        const vec3 p(r.x1 - 1.6f, 0, r.z1 - 1.8f - i * 1.9f);
        if (d.at(p.x, p.z, 0.6f, 0, [&] { b.lathe({0, 0, 0}, {{0.6f, 0}, {0.6f, 0.1f}, {0.55f, 0.14f}, {0, 0.14f}}, 24, Mat(M_PANEL, vec3(0.85f), 0.1f, 1)); b.torus({0, 0.11f, 0}, Y, 0.6f, 0.012f, 28, 5, Glow({1.0f, 0.75f, 0.35f}, 3)); b.cbox({0, 0.07f, 0}, {0.5f, 0.07f, 0.5f}); })) m.mark("fur", p + Y * 0.14f, -1.5707963f);
    }
    for (int k = 0; k < 9; ++k) { const float x = r.x0 + 1.5f + k * 1.3f; b.decal({x, 3.2f, r.z0 + kWall + 0.01f}, Z, Y, 0.9f, 1.4f, D_CONE, {1.0f, 0.8f, 0.5f}, 0.16f, 1); }
    // changing booths and clothes rails down the middle
    for (int i = 0; i < 2; ++i) d.at(r.x0 + 6.4f + i * 2.8f, r.z0 + 5.2f, 1.0f, 0.1f, [&] {
        for (int k = -1; k <= 1; k += 2) { b.cyl({k * 0.8f, 0, 0}, {k * 0.8f, 1.5f, 0}, 0.02f, 0.02f, 8, prop::Steel); b.box({k * 0.8f, 0.02f, 0}, {0.03f, 0.02f, 0.25f}, prop::Steel, 0.01f); }
        b.cyl({-0.82f, 1.5f, 0}, {0.82f, 1.5f, 0}, 0.018f, 0.018f, 8, prop::Steel);
        for (int k = 0; k < 12; ++k) { const vec3 cc{g.range(0.2f, 0.9f), g.range(0.15f, 0.7f), g.range(0.15f, 0.7f)}; const float x = -0.7f + k * 0.127f, l = g.range(0.3f, 0.45f); b.torus({x, 1.53f, 0}, X, 0.03f, 0.005f, 8, 4, prop::Steel, 4.5f); b.box({x, 1.44f - l, 0}, {0.022f, l, 0.2f}, Mat(M_FABRIC, cc, 0, 0.4f), 0.02f); }
        b.cbox({0, 0.75f, 0}, {0.8f, 0.75f, 0.2f});
    });
    d.wall(S_, 9.6f, 0.8f, 0.24f, [&] { prop::shelf(b, 1.5f, 2.0f, g, 2); });
    // the till: a glass counter full of small things
    d.at(r.x0 + 1.8f, r.z1 - 2.3f, 1.0f, 1.5707963f, [&] {
        prop::rug(b, 2.6f, 1.6f, {0.18f, 0.16f, 0.2f}, {0.85f, 0.65f, 0.3f});
        b.solid({0, 0.25f, 0}, {0.95f, 0.25f, 0.28f}, Mat(M_WOOD, vec3(0.6f, 0.42f, 0.36f), 0, 1), 0.03f);
        b.solid({0, 0.9f, 0}, {0.97f, 0.03f, 0.3f}, Mat(M_PLAIN, vec3(0.85f, 0.8f, 0.72f), 0.2f), 0.015f);
        for (int i = -1; i <= 1; i += 2) for (int k = -1; k <= 1; k += 2) b.box({i * 0.93f, 0.69f, k * 0.26f}, {0.02f, 0.19f, 0.02f}, Mat(M_GOLD, vec3(0.9f), 0.8f), 0.006f);
        b.cbox({0, 0.69f, 0}, {0.95f, 0.2f, 0.28f});
        for (int i = 0; i < 7; ++i) { const float x = -0.75f + i * 0.25f; b.torus({x, 0.56f, 0.05f}, glm::normalize(vec3(0, 1, 0.6f)), 0.06f, 0.012f, 14, 6, i % 2 ? Mat(M_GOLD, vec3(1), 0.9f) : prop::Steel); b.gem({x, 0.63f, 0.09f}, 0.022f, 0.045f, 6, Mat(M_PLAIN, i % 3 == 0 ? vec3(0.4f, 0.8f, 1) : i % 3 == 1 ? vec3(1, 0.25f, 0.3f) : vec3(0.4f, 1, 0.5f), 0.3f, 1, 0.6f)); }
        { auto q = b.at({0.55f, 0.93f, 0}, 0.2f); b.box({0, 0.12f, 0}, {0.2f, 0.12f, 0.16f}, Mat(M_METAL, vec3(0.55f, 0.2f, 0.22f), 0.4f), 0.03f); b.box({0, 0.32f, -0.08f}, {0.17f, 0.09f, 0.04f}, prop::Dark, 0.015f); b.text("SALE", {0, 0.32f, -0.035f}, X, Y, 0.08f, {0.4f, 1.0f, 0.6f}, 2); for (int i = 0; i < 12; ++i) b.box({-0.12f + (i % 4) * 0.08f, 0.245f, -0.02f + (i / 4) * 0.05f}, {0.03f, 0.008f, 0.018f}, Mat(M_PLAIN, vec3(0.9f)), 0.004f); }
        { auto q = b.at({-0.55f, 0.93f, 0.02f}, 0.3f); prop::plushie(b, {0.75f, 0.3f, 0.4f}, 0.34f, g); }
    });
    // three curtained booths on the mirror side
    for (int i = 0; i < 3; ++i) d.at(r.x0 + 0.9f, r.z0 + 1.1f + i * 1.35f, 0.62f, 1.5707963f, [&] {
        const vec3 cc = i == 0 ? vec3(0.62f, 0.12f, 0.2f) : i == 1 ? vec3(0.16f, 0.4f, 0.42f) : vec3(0.72f, 0.5f, 0.14f);
        for (int k = -1; k <= 1; k += 2) b.solid({k * 0.62f, 1.1f, 0}, {0.03f, 1.1f, 0.6f}, Mat(M_WOOD, vec3(0.55f, 0.4f, 0.36f), 0, 1), 0.01f);
        b.solid({0, 2.22f, 0.55f}, {0.68f, 0.07f, 0.06f}, Mat(M_GOLD, vec3(0.85f), 0.8f, 1), 0.02f);
        for (int k = 0; k < 11; ++k) b.cyl({-0.55f + k * 0.11f, 0.12f, 0.52f + 0.025f * (k % 2)}, {-0.55f + k * 0.11f, 2.17f, 0.52f + 0.025f * (k % 2)}, 0.075f, 0.055f, 7, Mat(M_FABRIC, cc * (k % 2 ? 1.0f : 0.8f), 0, 0.5f), false);
        b.cbox({0, 1.1f, 0.54f}, {0.6f, 1.1f, 0.06f});
        b.text(std::to_string(i + 1), {0, 2.22f, 0.62f}, X, Y, 0.1f, vec3(0.1f, 0.05f, 0.03f), 0, 0, true);
    });
    // the island in the middle: hat boxes, shoes and folded clothes on two tiers
    d.at(r.mid().x + 2.2f, r.mid().z + 0.9f, 1.35f, 0, [&] {
        prop::rug(b, 3.6f, 2.8f, {0.2f, 0.14f, 0.24f}, {0.85f, 0.7f, 0.4f});
        b.solid({0, 0.22f, 0}, {1.0f, 0.22f, 0.62f}, Mat(M_WOOD, vec3(0.62f, 0.44f, 0.38f), 0, 1), 0.03f);
        b.solid({0, 0.6f, 0}, {0.6f, 0.17f, 0.34f}, Mat(M_WOOD, vec3(0.7f, 0.5f, 0.42f), 0, 1), 0.03f);
        for (int i = 0; i < 6; ++i) { const float x = -0.82f + i * 0.33f; for (int s = -1; s <= 1; s += 2) { const int n = 2 + g.i(3); for (int k = 0; k < n; ++k) b.box({x, 0.465f + k * 0.045f, s * 0.48f}, {0.12f, 0.02f, 0.1f}, Mat(M_FABRIC, vec3{g.range(0.2f, 0.85f), g.range(0.15f, 0.7f), g.range(0.2f, 0.7f)}, 0, 0.4f), 0.012f); } }
        for (int i = 0; i < 3; ++i) { const float x = -0.38f + i * 0.38f, rr = 0.15f - 0.02f * (i % 2); float y = 0.77f; const int n = 1 + (i != 1 ? 1 : 2); for (int k = 0; k < n; ++k) { const vec3 cc = k % 2 ? vec3(0.85f, 0.8f, 0.7f) : i == 0 ? vec3(0.7f, 0.2f, 0.3f) : i == 1 ? vec3(0.2f, 0.45f, 0.5f) : vec3(0.8f, 0.55f, 0.2f); const float q = rr - k * 0.025f; b.cyl({x, y, 0}, {x, y + 0.15f, 0}, q, q, 18, Mat(M_CARDBOARD, cc, 0, 1)); b.cyl({x, y + 0.12f, 0}, {x, y + 0.17f, 0}, q + 0.01f, q + 0.01f, 18, Mat(M_CARDBOARD, cc * 0.7f, 0, 1)); y += 0.17f; } }
    });
    // pendant lamps over it, and paper lanterns strung from wall to wall
    for (int i = -1; i <= 1; ++i) { const vec3 q(r.mid().x + 2.2f + i * 0.8f, 0, r.mid().z + 0.9f); b.cyl(q + Y * 2.75f, q + Y * d.R.h, 0.008f, 0.008f, 4, prop::Dark, false); b.lathe(q + Y * 2.5f, {{0.2f, 0}, {0.17f, 0.1f}, {0.06f, 0.22f}, {0.02f, 0.27f}}, 16, Mat(M_GOLD, vec3(0.85f), 0.8f)); b.sphere(q + Y * 2.52f, vec3(0.06f), Glow({1, 0.85f, 0.6f}, 5), 6, 10); }
    for (int j = 0; j < 2; ++j) { std::vector<vec3> line; for (int k = 0; k <= 16; ++k) { const float t = k / 16.0f; line.push_back({glm::mix(r.x0 + 0.3f, r.x1 - 0.3f, t), 3.75f - 0.9f * std::sin(t * 3.14159f) * 0.6f, r.mid().z + (j ? 4.6f : -1.7f)}); } b.tube(line, 0.007f, 4, prop::Dark); for (int k = 1; k < 16; ++k) { const vec3 cc = k % 3 == 0 ? vec3(1, 0.45f, 0.3f) : k % 3 == 1 ? vec3(1, 0.85f, 0.45f) : vec3(0.45f, 0.8f, 1); b.sphere(line[k] - Y * 0.08f, vec3(0.055f, 0.065f, 0.055f), Glow(cc, 2.2f), 5, 8); } }
    // pictures of famous customers, and a carpet runner from the door
    d.poster(S_, 11.6f, 1.9f, D_POSTER_FRUIT, 1.1f);
    d.poster(E_, 9.2f, 2.0f, D_POSTER_PLUSH, 1.0f);
    b.box({r.x1 - 2.6f, 0.004f, 69}, {2.1f, 0.004f, 0.7f}, Mat(M_FABRIC, {0.4f, 0.07f, 0.13f}, 0, 0.6f), 0);
    for (int i = -1; i <= 1; i += 2) b.box({r.x1 - 2.6f, 0.0065f, 69 + i * 0.62f}, {2.1f, 0.003f, 0.03f}, Mat(M_PLAIN, {0.8f, 0.6f, 0.25f}), 0);
    { const vec3 p(r.x0 + 7.3f, 2.75f, r.z0 + kWall + 0.135f); b.text("COSMETICS", p, X, Y, 0.34f, {1.0f, 0.72f, 0.28f}, 3); }
    d.wall(E_, 11.2f, 1.1f, 0.26f, [&] { prop::lockers(b, 5, {0.85f, 0.55f, 0.2f}, g); });
    d.many(3, 0.35f, [&] { prop::plant(b, g); }, true);
    d.many(3, 0.4f, [&] { prop::boxes(b, g); }, true);
}

static void computerRoom(Map& m, int id) {
    Dresser d(m, id);
    Builder& b = m.b;
    Rng& g = m.rng;
    const Rect& r = d.r;
    d.wall(W_, r.d() / 2, 2.2f, 0.5f, [&] { prop::console(b, 4.0f, g); });
    m.mark("computer", {r.x0 + kWall + 0.3f, 1.95f, r.mid().z}, 1.5707963f);
    { auto s = b.at({r.x0 + kWall + 0.02f, 1.95f, r.mid().z}, 1.5707963f); b.box({0, 0, 0.1f}, {1.45f, 0.8f, 0.12f}, Mat(M_PLAIN, vec3(0.1f, 0.11f, 0.12f)), 0.04f); for (int i = -1; i <= 1; i += 2) { b.box({i * 1.62f, 0, 0.08f}, {0.14f, 0.7f, 0.08f}, Mat(M_VENT, vec3(0.5f), 0.4f).fit(), 0.02f); } }
    for (float t = 2; t < r.w() - 2; t += 0.68f) d.wall(N_, t, 0.33f, 0.47f, [&] { prop::server(b, g); });
    for (int i = 0; i < 3; ++i) m.lampAt({r.x0 + 3 + i * 3.0f, 1.3f, r.z0 + 1.6f}, {0.3f, 0.6f, 1.0f}, 0.7f, 5);
    d.wall(S_, 4.5f, 1.4f, 0, [&] { prop::screenWall(b, 4, 3, g); }, 1.9f);
    d.wall(S_, 4.5f, 0.9f, 0.45f, [&] { prop::desk(b, g); });
    d.at(r.x0 + 4.5f, r.z1 - 2.1f, 0.35f, 3.14159f, [&] { prop::chair(b, {0.75f, 0.42f, 0.12f}); });
    d.wall(S_, 8.8f, 1.1f, 0, [&] { prop::board(b, 2.0f, 1.3f, "SECTOR 9 NETWORK", {"FEEDS   7 of 12 online", "AIRLOCK   sealed, opens on approach", "THE HUSK   location unknown", "PLUSH   DO NOT POWER THE TOY LINE"}); }, 1.8f);
    d.wall(E_, r.d() - 1.4f, 0.4f, 0.35f, [&] { prop::plant(b, g); });
    d.at(r.mid().x + 1.2f, r.mid().z + 0.4f, 1.5f, 0, [&] {   // the planning table: a glowing model of the facility
        b.solid({0, 0.42f, 0}, {1.2f, 0.42f, 0.75f}, Mat(M_PANEL, vec3(0.3f, 0.34f, 0.4f), 0.3f, 1), 0.04f);
        b.box({0, 0.85f, 0}, {1.12f, 0.012f, 0.67f}, Mat(M_PLAIN, {0.02f, 0.10f, 0.14f}, 0, 1, 0.7f), 0.004f);
        for (const Room& R : m.rooms) { const vec3 q((R.r.mid().x - 51) * 0.0175f, 0.87f, (R.r.mid().z - 45) * 0.0145f), h(R.r.w() * 0.0083f, 0.006f + R.h * 0.004f, R.r.d() * 0.0068f); b.box(q + Y * h.y, h, Glow(R.safe ? vec3(1.0f, 0.7f, 0.25f) : vec3(0.15f, 0.6f, 0.85f), R.safe ? 1.6f : 0.9f), 0.003f); }
        b.decal({0, 1.35f, 0}, Z, -Y, 2.2f, 1.0f, D_CONE, {0.3f, 0.8f, 1.0f}, 0.12f, 1);
    });
    m.lampAt({r.mid().x + 1.2f, 1.3f, r.mid().z + 0.4f}, {0.3f, 0.75f, 1.0f}, 0.8f, 5);
    d.many(2, 0.75f, [&] { prop::boxes(b, g); }, true);
}

static void depot(Map& m, int id) {
    Dresser d(m, id);
    Builder& b = m.b;
    Rng& g = m.rng;
    const Rect& r = d.r;
    // the counter with the scale you drop loot on
    const vec3 c(r.mid().x + 1.5f, 0, r.z0 + 3.4f);
    d.at(c.x, c.z, 2.2f, 0, [&] {
        prop::counter(b, 4.0f, Mat(M_WOOD, vec3(0.75f), 0, 1));
        b.lathe({0, 0.94f, 0}, {{0.34f, 0}, {0.36f, 0.03f}, {0.5f, 0.09f}, {0.52f, 0.12f}, {0.46f, 0.11f}, {0.3f, 0.05f}, {0, 0.05f}}, 24, Mat(M_GOLD, vec3(0.95f), 0.9f, 0.6f));
        b.torus({0, 1.05f, 0}, Y, 0.53f, 0.014f, 28, 5, Glow({0.4f, 1.0f, 0.55f}, 4));
        b.decal({0, 1.55f, 0}, Z, -Y, 1.2f, 1.0f, D_CONE, {0.4f, 1.0f, 0.55f}, 0.22f, 1);
        for (int i = -1; i <= 1; i += 2) { b.solid({i * 1.95f, 2.0f, -0.2f}, {0.05f, 1.05f, 0.05f}, prop::Steel, 0.01f); for (float x = 0.75f; x < 1.95f; x += 0.14f) b.cyl({i * x, 0.95f, -0.2f}, {i * x, 2.4f, -0.2f}, 0.012f, 0.012f, 5, prop::Steel, false); }
        b.box({0, 2.75f, -0.1f}, {2.1f, 0.3f, 0.08f}, Mat(M_WOOD, vec3(0.5f)), 0.02f);
        b.text("TRADE DEPOT", {0, 2.8f, -0.01f}, X, Y, 0.26f, {1.0f, 0.8f, 0.3f}, 2.5f);
        b.text("drop loot in the bowl", {0, 2.55f, -0.01f}, X, Y, 0.09f, {0.6f, 1.0f, 0.7f}, 1.5f);
        { auto s = b.at({-1.3f, 0.94f, 0.05f}); b.box({0, 0.12f, 0}, {0.2f, 0.12f, 0.15f}, prop::Dark, 0.02f); b.box({0, 0.3f, -0.08f}, {0.18f, 0.08f, 0.02f}, Glow({0.3f, 1.0f, 0.5f}, 0.8f), 0.006f); }
        { auto s = b.at({1.3f, 0.94f, 0}); prop::lantern(b); }
    });
    m.mark("sell", {c.x, 1.02f, c.z}, 0);
    m.mark("contracts", {r.x0 + kWall + 0.16f, 1.75f, r.mid().z - 2.6f}, 1.5707963f);
    m.mark("gear", {r.x0 + kWall + 0.10f, 1.55f, 70.45f}, 1.5707963f);
    m.mark("sellboard", {r.x0 + 3.0f, 1.8f, r.z0 + kWall + 0.16f}, 0);
    m.lampAt({c.x + 1.3f, 1.4f, c.z + 0.3f}, {1.0f, 0.65f, 0.3f}, 1.0f, 6);
    m.lampAt({c.x, 1.7f, c.z + 0.3f}, {0.45f, 1.0f, 0.6f}, 0.7f, 4);
    for (float t = 2.8f; t < r.w() - 1.2f; t += 1.7f) if (t > 6) d.wall(N_, t, 0.8f, 0.24f, [&] { prop::shelf(b, 1.5f, 2.0f, g, 3); });
    for (float t = 1.6f; t < r.d() - 1.2f; t += 2.4f) d.wall(E_, t, 0.75f, 0.45f, [&] { prop::crate(b, 1.0f, g); if (g.chance(0.6f)) { auto s = b.at({0, 1.0f, 0}, 0.3f); prop::crate(b, 0.7f, g); } });
    d.wall(S_, 4.0f, 0.95f, 0.4f, [&] { prop::workbench(b, g); });
    d.wall(S_, 7.0f, 0.6f, 0.7f, [&] { prop::minecart(b, g); });
    d.poster(S_, 9.8f, 1.8f, D_POSTER_GEMS, 1.3f);
    d.at(r.x0 + 3.2f, r.z1 - 3.0f, 0.6f, 0.3f, [&] { prop::spool(b); });
    d.at(r.mid().x + 0.6f, r.z1 - 4.2f, 1.3f, 0.2f, [&] { prop::pallet(b); auto s = b.at({0, 0.13f, 0}); prop::crate(b, 0.9f, g); auto s2 = b.at({0.02f, 0.9f, 0}, 0.4f); prop::crate(b, 0.6f, g); });
    d.at(r.x0 + 2.4f, r.mid().z + 1.4f, 1.0f, 0.1f, [&] { prop::table(b, 1.7f, 0.9f, prop::Wood); for (int i = 0; i < 6; ++i) b.gem({-0.6f + i * 0.24f, 0.84f, 0.1f * (i % 2)}, 0.05f, 0.1f, 6, Mat(M_PLAIN, i % 3 == 0 ? vec3(0.5f, 0.9f, 1.0f) : i % 3 == 1 ? vec3(1.0f, 0.2f, 0.25f) : vec3(0.3f, 1.0f, 0.45f), 0.3f, 1, 0.5f)); auto q = b.at({0.6f, 0.77f, -0.2f}); prop::toolbox(b); });
    d.at(r.x1 - 3.6f, r.mid().z + 1.0f, 1.6f, 0, [&] { prop::rug(b, 2.8f, 2.0f, {0.2f, 0.32f, 0.2f}, {0.7f, 0.6f, 0.35f}); auto q = b.at({0, 0, 0.4f}, 3.14159f); prop::sofa(b, 1.7f, {0.45f, 0.3f, 0.16f}); });
    d.many(3, 0.4f, [&] { prop::barrel(b, {0.8f, 0.55f, 0.18f}); }, true);
    d.many(3, 0.5f, [&] { prop::crate(b, 0.7f, g); }, true);
}

static void gameRoom(Map& m, int id) {
    Dresser d(m, id);
    Builder& b = m.b;
    Rng& g = m.rng;
    const Rect& r = d.r;
    const vec3 red(1.0f, 0.18f, 0.12f);
    const vec3 p(r.x1 - 3.2f, 0, r.mid().z);
    d.at(p.x, p.z, 1.9f, -1.5707963f, [&] {   // the plinth; the statue itself is a posed Plush
        b.lathe({0, 0, 0}, {{1.7f, 0}, {1.7f, 0.18f}, {1.55f, 0.24f}, {1.35f, 0.24f}, {1.3f, 0.5f}, {1.2f, 0.55f}, {0, 0.55f}}, 32, Mat(M_PANEL, vec3(0.35f, 0.3f, 0.32f), 0.4f, 1.4f));
        for (int i = 0; i < 3; ++i) { auto s = b.at({0, 0, 0}, i * 1.047f); b.cbox({0, 0.27f, 0}, {1.2f, 0.28f, 0.75f}); }
        b.torus({0, 0.25f, 0}, Y, 1.48f, 0.03f, 36, 6, Glow(red, 4));
        b.decal({0, 0.56f, 0}, Y, -Z, 2.3f, 2.3f, D_BLOOD, vec3(1), 1, 4);
        { auto s = b.at({0, 0.33f, 1.36f}, 0, -0.35f); b.box({0, 0, 0}, {0.62f, 0.12f, 0.02f}, Mat(M_GOLD, vec3(0.8f), 0.8f, 0.8f), 0.01f); b.text("BE THE MONSTER", {0, 0, 0.024f}, X, Y, 0.078f, vec3(0.08f, 0.03f, 0.02f), 0, 0, true); }
        for (int i = -1; i <= 1; i += 2) { b.cyl({i * 1.5f, 0, 0.9f}, {i * 1.5f, 0.12f, 0.9f}, 0.1f, 0.12f, 12, prop::Dark); b.cyl({i * 1.5f, 0.12f, 0.9f}, {i * 1.45f, 0.17f, 0.85f}, 0.09f, 0.09f, 12, Glow(red, 5)); }
    });
    m.mark("plush", p + Y * 0.56f, -1.5707963f);
    m.mark("btm", {r.x1 - 6.0f, 1.35f, r.mid().z - 3.2f}, -1.9f);
    for (int i = -1; i <= 1; i += 2) m.spotAt({p.x - 1.6f, 0.4f, p.z + i * 1.4f}, glm::normalize(vec3(1.4f, 1.3f, -i * 1.1f)), 0.6f, red, 5, 8);
    m.spotAt({p.x - 2.6f, d.R.h - 0.3f, p.z}, glm::normalize(vec3(2.4f, -3.0f, 0)), 0.8f, {1.0f, 0.85f, 0.7f}, 14, 9);
    { auto s = b.at({r.x1 - kWall - 0.14f, 3.9f, r.mid().z}, -1.5707963f); b.box({0, 0, 0}, {2.9f, 0.5f, 0.05f}, Mat(M_PLAIN, vec3(0.09f, 0.05f, 0.06f)), 0.03f); b.text("BE THE MONSTER", {0, 0.02f, 0.06f}, X, Y, 0.40f, {1.0f, 0.2f, 0.15f}, 4); }
    { auto s = b.at({r.x1 - kWall - 0.01f, 1.8f, r.mid().z}, -1.5707963f); for (int i = -1; i <= 1; i += 2) { b.decal({i * 2.6f, 0, 0}, Z, Y, 1.8f, 2.3f, D_CLAW); b.decal({i * 1.6f, 0.3f, 0}, Z, Y, 1.8f, 1.8f, D_BLOOD, vec3(1), 1, 4); } }
    // the rest of the room is an arcade
    static const char* names[5] = {"APE INVADERS", "PONG ARMS", "SPLAT", "TREE RUNNER", "HUSK HUNT"};
    static const vec3 cols[5] = {{0.3f, 0.9f, 0.5f}, {0.3f, 0.5f, 1.0f}, {1.0f, 0.4f, 0.2f}, {0.9f, 0.8f, 0.2f}, {0.8f, 0.3f, 0.9f}};
    for (int i = 0; i < 5; ++i) if (d.wall(N_, 2.0f + i * 1.15f, 0.42f, 0.5f, [&] { prop::arcade(b, cols[i], names[i]); })) m.lampAt({r.x0 + 2.0f + i * 1.15f, 1.4f, r.z0 + 1.3f}, cols[i], 0.4f, 4);
    d.wall(S_, 2.6f, 0.65f, 0.6f, [&] { prop::clawMachine(b, g); });
    d.wall(S_, 5.6f, 0.5f, 0.42f, [&] { prop::vending(b, {0.6f, 0.15f, 0.6f}, "FEAR FUEL"); });
    d.at(r.x0 + 3.6f, r.mid().z + 1.8f, 1.6f, 0, [&] { prop::rug(b, 3.0f, 2.6f, {0.2f, 0.1f, 0.35f}, {0.75f, 0.25f, 0.4f}); { auto s = b.at({-0.5f, 0, 0}, 1.5707963f); prop::sofa(b, 2.0f, {0.3f, 0.12f, 0.4f}); } });
    d.poster(S_, 9.0f, 1.9f, D_POSTER_PLUSH, 1.4f);
    // neon tubes along the walls and a rope line up to the statue
    for (int s : {N_, S_}) for (float t = 1.2f; t < d.len(s) - 1; t += 2.4f) { const vec3 q = d.wallPos(s, t, 0.14f) + Y * 3.6f; const vec3 col = ((int)(t / 2.4f)) % 2 ? vec3(1.0f, 0.2f, 0.5f) : vec3(0.35f, 0.5f, 1.0f); b.tube({q - X * 0.9f, q + X * 0.9f}, 0.025f, 6, Glow(col, 5)); b.decal(q + (s == N_ ? Z : -Z) * 0.02f, s == N_ ? Z : -Z, Y, 2.6f, 1.2f, D_SOFT, col, 0.25f, 1); m.lampAt(q + (s == N_ ? Z : -Z) * 0.3f, col, 0.5f, 5, 0.3f); }
    for (int s = -1; s <= 1; s += 2) for (int i = 0; i < 4; ++i) {
        const vec3 q(r.x1 - 9.4f + i * 1.3f, 0, r.mid().z + s * 1.5f);
        b.lathe(q, {{0.16f, 0}, {0.16f, 0.03f}, {0.025f, 0.06f}, {0.025f, 0.9f}, {0.045f, 0.93f}, {0, 0.98f}}, 10, Mat(M_GOLD, vec3(0.9f), 0.9f, 1));
        b.cbox(q + Y * 0.45f, {0.05f, 0.45f, 0.05f});
        if (i < 3) { std::vector<vec3> p; for (int k = 0; k <= 6; ++k) { const float t = k / 6.0f; p.push_back(q + vec3(t * 1.3f, 0.86f - 0.7f * t * (1 - t), 0)); } b.tube(p, 0.022f, 6, Mat(M_FABRIC, {0.6f, 0.06f, 0.1f}, 0, 0.3f)); }
        d.taken.push_back({q.x, q.z, 0.3f, 0});
    }
    d.at(r.x0 + 6.8f, r.mid().z - 0.6f, 1.2f, 0.3f, [&] {   // air hockey
        b.solid({0, 0.4f, 0}, {1.05f, 0.4f, 0.55f}, Mat(M_PLAIN, {0.12f, 0.14f, 0.3f}, 0.2f), 0.05f);
        b.box({0, 0.82f, 0}, {0.98f, 0.01f, 0.48f}, Mat(M_PLAIN, vec3(0.9f), 0.1f, 1, 0.15f), 0);
        for (int k = -1; k <= 1; k += 2) { b.box({0, 0.85f, k * 0.52f}, {1.05f, 0.04f, 0.035f}, Glow({0.3f, 0.6f, 1.0f}, 1.5f), 0.01f); b.box({k * 0.55f, 0.832f, 0}, {0.012f, 0.002f, 0.48f}, Mat(M_PLAIN, {0.9f, 0.1f, 0.15f}), 0); b.lathe({k * 0.7f, 0.83f, 0.1f * k}, {{0.07f, 0}, {0.07f, 0.03f}, {0.03f, 0.04f}, {0.03f, 0.08f}, {0, 0.09f}}, 12, Mat(M_PLAIN, {0.9f, 0.15f, 0.15f})); }
    });
    // the trophy wall: what is left of the last rounds
    d.at(r.mid().x + 0.4f, r.z1 - 2.2f, 1.1f, 0.15f, [&] {   // a pool table nobody finished playing on
        b.solid({0, 0.72f, 0}, {1.1f, 0.1f, 0.6f}, Mat(M_WOOD, vec3(0.5f, 0.3f, 0.26f), 0, 1), 0.04f);
        b.box({0, 0.825f, 0}, {1.0f, 0.004f, 0.5f}, Mat(M_FABRIC, {0.08f, 0.34f, 0.22f}, 0, 0.5f), 0);
        for (int i = -1; i <= 1; i += 2) { b.box({0, 0.85f, i * 0.55f}, {1.1f, 0.035f, 0.05f}, prop::Wood, 0.015f); b.box({i * 1.05f, 0.85f, 0}, {0.05f, 0.035f, 0.6f}, prop::Wood, 0.015f); for (int k = -1; k <= 1; k += 2) b.cyl({i * 0.95f, 0, k * 0.45f}, {i * 0.95f, 0.64f, k * 0.45f}, 0.05f, 0.08f, 10, prop::Wood); }
        static const vec3 ball[7] = {{0.95f, 0.8f, 0.1f}, {0.1f, 0.2f, 0.8f}, {0.8f, 0.1f, 0.1f}, {0.4f, 0.1f, 0.5f}, {0.9f, 0.4f, 0.1f}, {0.05f, 0.05f, 0.05f}, {0.95f, 0.95f, 0.9f}};
        for (int i = 0; i < 7; ++i) b.sphere({g.range(-0.85f, 0.85f), 0.86f, g.range(-0.38f, 0.38f)}, vec3(0.032f), Mat(M_PLAIN, ball[i], 0.3f), 6, 9);
        b.cyl({-0.5f, 0.86f, 0.1f}, {0.7f, 0.93f, 0.56f}, 0.008f, 0.014f, 7, prop::Wood);
        b.decal({0.3f, 0.832f, 0.1f}, Y, Z, 0.8f, 0.6f, D_BLOOD, vec3(1), 0.9f, 4);
    });
    { const vec3 q(r.mid().x + 0.4f, 0, r.z1 - 2.2f); for (int i = -1; i <= 1; i += 2) b.cyl(q + vec3(i * 0.6f, 2.5f, 0), q + vec3(i * 0.6f, d.R.h, 0), 0.01f, 0.01f, 4, prop::Dark, false); b.box(q + Y * 2.45f, {0.8f, 0.05f, 0.16f}, Mat(M_PLAIN, {0.1f, 0.3f, 0.2f}, 0.3f), 0.03f); b.box(q + Y * 2.395f, {0.72f, 0.006f, 0.11f}, Glow({1, 0.85f, 0.6f}, 4), 0); m.lampAt(q + Y * 2.2f, {1, 0.8f, 0.55f}, 1.2f, 5); }
    for (int i = 0; i < 3; ++i) d.at(r.x0 + 1.5f + 0.9f * (i % 2), r.z1 - 1.4f - i * 0.95f, 0.45f, 0, [&] { const vec3 cc = i == 0 ? vec3(0.75f, 0.25f, 0.4f) : i == 1 ? vec3(0.25f, 0.45f, 0.75f) : vec3(0.8f, 0.6f, 0.2f); b.lathe({0, 0, 0}, {{0.3f, 0}, {0.42f, 0.08f}, {0.42f, 0.2f}, {0.3f, 0.34f}, {0.12f, 0.36f}, {0, 0.31f}}, 16, Mat(M_FABRIC, cc, 0, 0.4f)); b.cbox({0, 0.14f, 0}, {0.32f, 0.14f, 0.32f}); });
    { auto s = b.at({r.x0 + kWall, 2.1f, r.mid().z + 2.0f}, 1.5707963f); prop::screenWall(b, 3, 2, g); }
    { auto s = b.at({r.x1 - kWall - 0.03f, 1.1f, r.mid().z + 5.0f}, -1.5707963f); b.box({0, 0, 0.1f}, {0.9f, 0.03f, 0.12f}, prop::Wood, 0.01f); b.box({0, 0.6f, 0.1f}, {0.9f, 0.03f, 0.12f}, prop::Wood, 0.01f); for (int i = 0; i < 6; ++i) { auto q = b.at({-0.7f + (i % 3) * 0.7f, (i / 3) * 0.6f + 0.03f, 0.1f}); if (i % 2) prop::plushie(b, {0.6f, 0.15f, 0.2f}, 0.4f, g); else b.lathe({0, 0, 0}, {{0.1f, 0}, {0.1f, 0.04f}, {0.03f, 0.06f}, {0.03f, 0.16f}, {0.11f, 0.24f}, {0.13f, 0.38f}, {0.1f, 0.36f}}, 14, Mat(M_GOLD, vec3(1), 0.9f)); } }
    d.wall(N_, 10.6f, 1.3f, 0, [&] { prop::board(b, 2.5f, 1.5f, "HOW IT WORKS", {"Vote for a map in the lobby.", "One ape is picked as the monster.", "Monster: grab with GRIP, then pull to rip.", "Survivors: hide until the clock runs out.", "Empty places are filled with bots."}); }, 1.9f);
}

void facility::build(Map& m) {
    m.name = "Facility";
    m.lightFile = "facility.olv";
    m.rng = Rng(20261);
    m.fog = {0.008f, 0.010f, 0.012f, 0.016f};
    Style safe = safeStyle();
    Style at = safe; at.lamp = LAMP_HANG; at.lampPower = 3.2f; at.lampStep = 6; at.ceiling = CEIL_TRUSS; at.ceil = Mat(M_PANEL, vec3(0.4f, 0.44f, 0.48f), 0.2f, 4); at.floor = Mat(M_TILE, vec3(0.62f, 0.64f, 0.64f), 0, 2.4f); at.wallUp = Mat(M_PLAIN, vec3(0.72f, 0.72f, 0.67f), 0, 2.5f);
    Style ward = safe; ward.wallUp = Mat(M_PLAIN, vec3(0.52f, 0.3f, 0.36f), 0, 2); ward.wallLow = Mat(M_WOOD, vec3(0.8f, 0.66f, 0.55f), 0, 1.6f); ward.floor = Mat(M_CHECKER, vec3(0.75f, 0.72f, 0.72f), 0, 2); ward.lampPower = 0.75f; ward.stripe = {0.95f, 0.75f, 0.3f};
    Style comp = safe; comp.wallUp = Mat(M_PANEL, vec3(0.42f, 0.5f, 0.58f), 0.1f, 2.4f); comp.wallLow = Mat(M_PANEL, vec3(0.28f, 0.33f, 0.4f), 0.2f, 1.6f); comp.floor = Mat(M_RUBBER, vec3(0.45f, 0.5f, 0.55f), 0, 1); comp.lampPower = 1.1f; comp.lampCol = {0.8f, 0.92f, 1.0f}; comp.stripe = {0.25f, 0.7f, 1.0f};
    Style dep = safe; dep.wallUp = Mat(M_BRICK, vec3(0.9f), 0, 2); dep.wallLow = Mat(M_WOOD, vec3(0.75f), 0, 1.4f); dep.floor = Mat(M_WOOD, vec3(0.72f), 0, 1.8f); dep.lamp = LAMP_HANG; dep.lampPower = 1.4f; dep.lampCol = {1.0f, 0.8f, 0.52f}; dep.ceiling = CEIL_PIPES; dep.ceil = Mat(M_WOOD, vec3(0.45f), 0, 2); dep.stripe = {0.3f, 0.6f, 0.35f};
    Style gam = safe; gam.wallUp = Mat(M_PLAIN, vec3(0.4f, 0.31f, 0.46f), 0, 2); gam.wallLow = Mat(M_PANEL, vec3(0.3f, 0.2f, 0.34f), 0.2f, 1.6f); gam.floor = Mat(M_FABRIC, vec3(0.42f, 0.28f, 0.44f), 0, 0.8f); gam.lampPower = 1.5f; gam.lampCol = {0.95f, 0.78f, 1.0f}; gam.stripe = {0.9f, 0.2f, 0.4f}; gam.ceil = Mat(M_CEILING, vec3(0.4f, 0.35f, 0.42f), 0, 2.4f);
    Style air = safe; air.wallUp = Mat(M_METAL, vec3(0.7f, 0.72f, 0.74f), 0.4f, 2); air.wallLow = Mat(M_HAZARD, vec3(0.9f), 0, 1.4f); air.floor = Mat(M_TREAD, vec3(0.75f), 0.4f, 1); air.lamp = LAMP_CAGE; air.lampCol = {1.0f, 0.5f, 0.25f}; air.lampPower = 2.4f; air.lampStep = 4; air.ceiling = CEIL_PIPES; air.ceil = Mat(M_METAL, vec3(0.5f), 0.4f, 2);

    Style dng = dangerStyle();
    Style hall = dng; hall.lampStep = 9; hall.floor = Mat(M_FLOOR, vec3(0.66f, 0.68f, 0.68f), 0, 3);
    Style caf = dng; caf.floor = Mat(M_CHECKER, vec3(0.72f), 0, 2); caf.wallLow = Mat(M_WALLTILE, vec3(0.62f, 0.76f, 0.7f), 0, 1.2f); caf.ceil = Mat(M_CEILING, vec3(0.7f), 0, 2.4f); caf.ceiling = CEIL_TILES; caf.lamp = LAMP_PANEL; caf.lampCol = {1.0f, 0.9f, 0.68f}; caf.lampStep = 6;
    Style kit = caf; kit.floor = Mat(M_TILE, vec3(0.7f, 0.68f, 0.62f), 0, 1.6f); kit.wallUp = Mat(M_WALLTILE, vec3(0.78f), 0, 1.2f); kit.gore = 0.35f;
    Style wash = kit; wash.wallLow = Mat(M_WALLTILE, vec3(0.45f, 0.62f, 0.66f), 0, 1.0f); wash.floor = Mat(M_TILE, vec3(0.55f, 0.62f, 0.62f), 0, 1.2f); wash.lamp = LAMP_TUBE; wash.lampCol = {0.7f, 0.95f, 0.9f};
    Style off = dng; off.wallUp = Mat(M_PLAIN, vec3(0.6f, 0.58f, 0.46f), 0, 2); off.wallLow = Mat(M_WOOD, vec3(0.6f), 0, 1.6f); off.floor = Mat(M_FABRIC, vec3(0.38f, 0.42f, 0.46f), 0, 0.8f); off.ceil = Mat(M_CEILING, vec3(0.72f), 0, 2.4f); off.ceiling = CEIL_TILES; off.lamp = LAMP_PANEL; off.lampStep = 5; off.lampCol = {1.0f, 0.95f, 0.8f};
    Style srv = dng; srv.floor = Mat(M_GRATE, vec3(0.7f), 0.4f, 1); srv.wallUp = srv.wallLow = Mat(M_PANEL, vec3(0.4f, 0.46f, 0.52f), 0.2f, 2.4f); srv.lampPower = 0.8f; srv.stripe = {0.2f, 0.55f, 0.9f}; srv.gore = 0.05f;
    Style lab = dng; lab.floor = Mat(M_TILE, vec3(0.75f, 0.8f, 0.8f), 0, 2.4f); lab.wallUp = Mat(M_PANEL, vec3(0.76f, 0.8f, 0.78f), 0.1f, 3); lab.wallLow = Mat(M_WALLTILE, vec3(0.72f, 0.82f, 0.82f), 0, 1.4f); lab.stripe = {0.3f, 0.75f, 0.4f}; lab.lampPower = 2.0f; lab.gore = 0.25f;
    Style con = dng; con.floor = Mat(M_TREAD, vec3(0.6f), 0.3f, 1.2f); con.wallUp = Mat(M_METAL, vec3(0.5f, 0.5f, 0.48f), 0.3f, 2.4f); con.wallLow = Mat(M_RUST, vec3(0.7f), 0.1f, 2); con.lampCol = {1.0f, 0.42f, 0.28f}; con.lamp = LAMP_CAGE; con.lampPower = 2.2f; con.gore = 0.5f; con.lampStep = 6;
    Style war = dng; war.wallUp = Mat(M_CORRUGATED, vec3(0.6f, 0.65f, 0.66f), 0.2f, 2.4f); war.wallLow = Mat(M_CONCRETE, vec3(0.65f), 0, 2.4f); war.lowH = 2.0f; war.ceiling = CEIL_TRUSS; war.ceil = Mat(M_CORRUGATED, vec3(0.42f), 0.2f, 2); war.lamp = LAMP_HANG; war.lampPower = 7; war.lampStep = 8; war.lampCol = {1.0f, 0.82f, 0.55f}; war.stripe = {0.9f, 0.65f, 0.1f}; war.gore = 0.08f;
    Style rea = war; rea.floor = Mat(M_TREAD, vec3(0.62f), 0.3f, 1.4f); rea.wallUp = Mat(M_PANEL, vec3(0.5f, 0.56f, 0.6f), 0.2f, 3); rea.lampCol = {0.6f, 0.8f, 1.0f}; rea.lampPower = 3; rea.lampDead = 0.5f;
    Style toy = dng; toy.wallUp = Mat(M_WALLPAPER, vec3(0.95f), 0, 2.4f); toy.wallLow = Mat(M_WOOD, vec3(0.62f, 0.4f, 0.4f), 0, 1.6f); toy.floor = Mat(M_CHECKER, vec3(0.7f, 0.68f, 0.66f), 0, 3); toy.lampCol = {1.0f, 0.72f, 0.42f}; toy.lamp = LAMP_HANG; toy.lampPower = 3.2f; toy.gore = 0.35f; toy.stripe = {0.85f, 0.25f, 0.25f};
    Style vau = dng; vau.floor = Mat(M_TILE, vec3(0.42f, 0.44f, 0.46f), 0.2f, 3); vau.wallUp = vau.wallLow = Mat(M_METAL, vec3(0.52f, 0.52f, 0.5f), 0.6f, 2.4f); vau.lampPower = 1.2f; vau.lampCol = {1.0f, 0.85f, 0.6f}; vau.lampDead = 0; vau.gore = 0.04f; vau.stripe = {0.85f, 0.68f, 0.25f};
    Style tun = dng; tun.floor = Mat(M_SOIL, vec3(0.75f), 0, 2); tun.wallUp = Mat(M_BRICK, vec3(0.6f, 0.6f, 0.58f), 0, 2.4f); tun.wallLow = Mat(M_BRICK, vec3(0.45f, 0.48f, 0.45f), 0, 2.4f); tun.lamp = LAMP_CAGE; tun.lampCol = {1.0f, 0.62f, 0.3f}; tun.lampPower = 2.6f; tun.lampStep = 9; tun.dirt = 1; tun.lampDead = 0.3f;
    Style cave; cave.floor = Mat(M_ROCK, vec3(0.62f, 0.58f, 0.58f), 0, 3); cave.wallUp = cave.wallLow = cave.ceil = cave.trim = Mat(M_ROCK, vec3(0.6f, 0.6f, 0.66f), 0, 2.4f); cave.lowH = 0.1f; cave.ribs = 0; cave.ceiling = CEIL_ROCK; cave.lamp = LAMP_NONE; cave.dirt = 0.6f; cave.gore = 0.6f; cave.stripe = vec3(0.2f);

    // ---------------- the floor plan (metres)
    const int rAt = m.room("ATRIUM", 40, 62, 60, 82, 7.5f, at, true), rWa = m.room("WARDROBE", 26, 62, 40, 76, 4, ward, true), rCo = m.room("COMPUTER ROOM", 28, 76, 40, 86, 3.5f, comp, true),
              rDe = m.room("TRADE DEPOT", 60, 62, 74, 74, 4, dep, true), rGa = m.room("GAME ROOM", 60, 74, 76, 88, 5, gam, true), rAi = m.room("AIRLOCK", 46, 56, 54, 62, 4, air, true);
    const int rMa = m.room("MAIN HALL", 8, 52, 92, 56, 4, hall), rSp = m.room("NORTH HALL", 48, 8, 52, 52, 4, hall);
    const int rCa = m.room("CAFETERIA", 30, 36, 48, 52, 4.5f, caf), rKi = m.room("KITCHEN", 20, 40, 30, 52, 3.5f, kit), rBa = m.room("WASHROOM", 8, 40, 20, 52, 3.5f, wash),
              rOf = m.room("OFFICES", 30, 22, 48, 36, 3.5f, off), rSe = m.room("SERVER ROOM", 8, 28, 30, 40, 4, srv), rLa = m.room("LABORATORY", 8, 8, 30, 28, 4.5f, lab),
              rCn = m.room("CONTAINMENT", 30, 8, 48, 22, 5, con), rWh = m.room("WAREHOUSE", 52, 28, 76, 52, 8, war), rDo = m.room("LOADING DOCK", 76, 34, 92, 52, 6, war),
              rRe = m.room("REACTOR", 52, 8, 76, 28, 9, rea), rVa = m.room("VAULT", 76, 8, 92, 20, 4, vau), rTo = m.room("TOY LINE", 76, 20, 92, 34, 5, toy),
              rTu = m.room("OLD TUNNEL", 8, 2, 92, 8, 3.5f, tun), rNe = m.room("THE NEST", 92, 30, 112, 56, 6.5f, cave), rMe = m.room("MEDBAY", -8, 42, 8, 56, 3.5f, lab), rQu = m.room("CREW QUARTERS", -8, 26, 8, 42, 3.5f, off);
    // safe doors
    m.door(40, 69, false, 2.4f, 2.6f, DOOR_AUTO);
    m.door(40, 79, false, 1.8f, 2.4f, DOOR_AUTO);
    m.door(60, 68, false, 2.4f, 2.6f, DOOR_AUTO);
    m.door(60, 78, false, 2.4f, 2.6f, DOOR_AUTO);
    m.door(33, 76, true, 1.8f, 2.4f, DOOR_AUTO);
    m.door(50, 62, true, 3.0f, 2.9f, DOOR_BLAST);
    m.door(50, 56, true, 3.0f, 2.9f, DOOR_BLAST);
    // danger doors
    m.door(40, 52, true, 2.4f, 2.6f);
    m.door(25, 52, true);
    m.door(14, 52, true);
    m.door(50, 52, true, 3.0f, 3.0f);
    m.door(66, 52, true, 4.0f, 3.2f);
    m.door(86, 52, true, 2.4f, 2.6f);
    m.door(92, 54, false, 2.6f, 2.8f);
    m.door(8, 54, false, 2.4f, 2.6f);
    m.door(30, 46, false);
    m.door(20, 46, false);
    m.door(48, 44, false, 2.4f, 2.6f);
    m.door(48, 30, false);
    m.door(48, 15, false, 2.4f, 2.6f);
    m.door(38, 36, true);
    m.door(40, 22, true);
    m.door(30, 32, false);
    m.door(14, 40, true);
    m.door(18, 28, true, 2.4f, 2.6f);
    m.door(30, 15, false, 2.4f, 2.6f);
    m.door(52, 40, false, 3.0f, 3.0f);
    m.door(52, 18, false, 3.0f, 3.0f);
    m.door(76, 44, false, 4.0f, 3.2f);
    m.door(64, 28, true, 3.0f, 3.0f);
    m.door(76, 14, false, 2.4f, 2.6f);
    m.door(76, 25, false, 2.4f, 2.6f);
    m.door(86, 34, true, 2.4f, 2.6f);
    m.door(92, 44, false, 2.6f, 2.8f);
    m.door(19, 8, true);
    m.door(50, 8, true, 2.4f, 2.6f);
    m.door(64, 8, true);
    m.door(0, 42, true, 2.0f, 2.4f);
    m.door(8, 34, false);

    m.mirror.enabled = true;
    m.mirror.room = rWa;
    m.mirror.center = {26 + kWall, 1.45f, 69};
    m.mirror.normal = X;
    m.mirror.right = {0, 0, -1};
    m.mirror.up = Y;
    m.mirror.halfW = 1.9f;
    m.mirror.halfH = 1.25f;

    m.shell();
    atrium(m, rAt);
    wardrobe(m, rWa);
    computerRoom(m, rCo);
    depot(m, rDe);
    gameRoom(m, rGa);
    {
        Dresser d(m, rAi);
        for (int s : {W_, E_}) { d.wall(s, 1.6f, 0.4f, 0, [&] { prop::extinguisher(m.b); }, 1.2f); d.wall(s, 4.2f, 0.3f, 0, [&] { prop::fuseBox(m.b, m.rng); }, 1.5f); }
        d.poster(S_, 1.3f, 1.8f, D_POSTER_HEAR, 1.0f);
        d.poster(N_, 1.3f, 1.8f, D_POSTER_QUIET, 1.0f);
        for (float x : {47.2f, 52.8f}) { auto s = m.b.at({x, 3.5f, 59}); prop::beacon(m.b, {1, 0.4f, 0.1f}); }
    }
    auto go = [&](int id, void (*f)(Dresser&), int tier) {
        Dresser d(m, id);
        d.tier = tier;
        f(d);
        const Room& R = m.rooms[id];
        const float area = R.r.w() * R.r.d();
        d.details(id == rNe ? 3 : id == rMa ? 3 : area > 180 ? 2 : 1, id == rKi || id == rCn || id == rNe || id == rMe);
    };
    go(rMa, dress::corridor, 0);
    go(rSp, dress::corridor, 0);
    go(rCa, dress::cafeteria, 0);
    go(rKi, dress::kitchen, 0);
    go(rBa, dress::washroom, 0);
    go(rOf, dress::offices, 1);
    go(rSe, dress::servers, 1);
    go(rLa, dress::labs, 1);
    go(rCn, dress::containment, 2);
    go(rWh, dress::warehouse, 1);
    go(rDo, dress::dock, 1);
    go(rRe, dress::reactor, 1);
    go(rVa, dress::vault, 2);
    go(rTo, dress::toyline, 1);
    go(rTu, dress::tunnel, 1);
    go(rNe, dress::lair, 2);
    go(rMe, dress::medbay, 1);
    go(rQu, dress::quarters, 1);
    {   // whatever it caught in the main hall, it dragged home
        Dresser d(m, rMa);
        d.trail({{66, 0, 54.6f}, {60, 0, 53.8f}, {53.5f, 0, 54.2f}, {50.6f, 0, 52.4f}, {50.2f, 0, 46}, {49.6f, 0, 38}, {50.3f, 0, 31}});
        d.trail({{24, 0, 53.4f}, {30, 0, 54.5f}, {37.5f, 0, 53.8f}, {39.5f, 0, 51.4f}});
    }
    // where the Husk may start
    m.mark("husk", {20, 0, 18}, 0);
    m.mark("husk", {64, 0, 12}, 0);
    m.mark("husk", {100, 0, 42}, 0);
    m.mark("husk", {39, 0, 28}, 0);
    m.finish();
}

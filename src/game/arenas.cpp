// Be the Monster: the waiting lobby and the three maps you vote on.
#include "game/dress.h"

using glm::vec3;
static const vec3 X(1, 0, 0), Y(0, 1, 0), Z(0, 0, 1);

const char* const btm::kMapNames[btm::kMaps] = {"TOY FACTORY", "COLD WARD", "DEEP STORAGE"};
const char* const btm::kMapBlurbs[btm::kMaps] = {"Conveyors, claw machines, warm light", "A flooded hospital with the power half out", "Racks to climb and long sight lines"};

const char* const btm::kDenNames[btm::kDens] = {"THE PLUSH", "THE HUSK", "THE NEEDLE"};

void btm::buildLobby(Map& m) {
    m.name = "Lobby";
    m.lightFile = "lobby.olv";
    m.rng = Rng(515);
    m.fog = {0.010f, 0.007f, 0.009f, 0.014f};
    Style s = safeStyle();
    s.floor = Mat(M_FLOOR, vec3(0.62f, 0.62f, 0.66f), 0, 3);
    s.wallUp = Mat(M_PANEL, vec3(0.5f, 0.5f, 0.56f), 0.2f, 3);
    s.wallLow = Mat(M_PANEL, vec3(0.32f, 0.3f, 0.36f), 0.2f, 2);
    s.lowH = 1.4f;
    s.stripe = {0.9f, 0.18f, 0.14f};
    s.ceil = Mat(M_CORRUGATED, vec3(0.3f, 0.31f, 0.34f), 0.2f, 3);
    s.ceiling = CEIL_TRUSS;
    s.lamp = LAMP_HANG;
    s.lampPower = 3;
    s.lampStep = 6.5f;
    s.dirt = 0.4f;
    const int main = m.room("STAGING HALL", 0, 0, 22, 16, 6, s, true), side = m.room("PREP ROOM", 22, 3, 30, 13, 3.6f, s, true);
    m.door(22, 8, false, 3, 2.8f);
    // a room for each monster, along the back of the hall
    const float denX[kDens + 1] = {0, 7, 15, 22}, denDoor[kDens] = {3.5f, 8.6f, 18.5f};
    const vec3 denCol[kDens] = {{1.0f, 0.35f, 0.3f}, {1.0f, 0.62f, 0.25f}, {0.3f, 0.95f, 0.8f}};
    int den[kDens];
    for (int i = 0; i < kDens; ++i) {
        Style t = s;
        t.wallUp = Mat(M_PANEL, glm::mix(vec3(0.3f), denCol[i], 0.22f), 0.1f, 3);
        t.ribs = 0;   // nothing across the names
        t.lamp = LAMP_CAGE;
        t.lampCol = glm::mix(vec3(1), denCol[i], 0.5f);
        t.lampPower = 2.2f;
        den[i] = m.room(kDenNames[i], denX[i], 16, denX[i + 1], 23, 4.2f, t, true);
        m.door(denDoor[i], 16, true, 2.0f, 2.8f);
    }
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    {
        Dresser d(m, main);
        // three vote pads in front of three big posters
        const int post[3] = {D_POSTER_PLUSH, D_POSTER_BIO, D_POSTER_VOLT};
        const vec3 col[3] = {{1.0f, 0.55f, 0.25f}, {0.4f, 0.85f, 1.0f}, {1.0f, 0.85f, 0.3f}};
        for (int i = 0; i < kMaps; ++i) {
            const float x = 5.0f + i * 6.0f;
            d.taken.push_back({x, 3.2f, 1.6f, 0});
            {
                auto q = b.at({x, 0, kWall + 0.12f});
                b.box({0, 2.6f, 0.05f}, {1.9f, 1.55f, 0.05f}, Mat(M_METAL, vec3(0.25f), 0.5f), 0.03f);
                b.box({0, 2.75f, 0.1f}, {1.75f, 1.2f, 0.01f}, Mat(M_PLAIN, col[i] * 0.16f, 0, 1, 0.6f), 0.004f);
                b.decal({-0.85f, 2.8f, 0.115f}, Z, Y, 1.5f, 1.5f, post[i]);
                for (int k = 0; k < 5; ++k) b.decal({0.75f, 3.4f - k * 0.27f, 0.115f}, Z, Y, 1.2f - (k % 3) * 0.2f, 0.12f, D_SOFT, col[i], 0.7f, 1);
                b.text(kMapNames[i], {0, 1.32f, 0.12f}, X, Y, 0.2f, col[i], 2.5f);
            }
            {
                auto q = b.at({x, 0, 3.2f});
                b.lathe({0, 0, 0}, {{1.25f, 0}, {1.25f, 0.06f}, {1.15f, 0.1f}, {0, 0.1f}}, 32, Mat(M_TREAD, vec3(0.6f), 0.4f, 1));
                b.torus({0, 0.09f, 0}, Y, 1.18f, 0.025f, 36, 5, Glow(col[i], 4));
                b.text(std::to_string(i + 1), {0, 0.11f, 0}, X, -Z, 0.9f, col[i], 1.5f);
                b.cbox({0, 0.05f, 0}, {0.9f, 0.05f, 0.9f});
            }
            m.mark("vote", {x, 0.1f, 3.2f}, 0);
            m.spotAt({x, d.R.h - 0.6f, 4.6f}, glm::normalize(vec3(0, -2.4f, -2.6f)), 0.8f, glm::mix(col[i], vec3(1), 0.4f), 12, 9);
        }
        m.mark("timer", {11, 4.75f, 0.42f}, 0);
        // a window onto something that should stay behind glass
        {
            auto q = b.at({kWall + 0.12f, 0, 8}, 1.5707963f);
            b.box({0, 2.3f, 0.02f}, {3.3f, 1.35f, 0.02f}, Mat(M_PLAIN, vec3(0.02f, 0.02f, 0.025f), 0.3f), 0.004f);
            for (int i = -1; i <= 1; i += 2) { b.box({0, 2.3f + i * 1.4f, 0.08f}, {3.45f, 0.1f, 0.1f}, prop::Steel, 0.02f); b.box({i * 3.35f, 2.3f, 0.08f}, {0.1f, 1.4f, 0.1f}, prop::Steel, 0.02f); }
            b.decal({0.8f, 2.4f, 0.06f}, Z, Y, 2.0f, 2.0f, D_HAND, vec3(1), 1, 4);
            b.decal({-1.4f, 2.2f, 0.06f}, Z, Y, 2.2f, 2.2f, D_CLAW, vec3(6), 1);
            b.decal({-1.2f, 2.5f, 0.05f}, Z, Y, 1.0f, 0.6f, D_SOFT, {1, 0.25f, 0.1f}, 0.35f, 1);
            b.text("OBSERVATION", {0, 3.95f, 0.1f}, X, Y, 0.16f, {1, 0.3f, 0.2f}, 2);
        }
        d.at(3.4f, 11.2f, 1.6f, 0.4f, [&] { prop::rug(b, 3.0f, 2.6f, {0.35f, 0.08f, 0.1f}, {0.6f, 0.5f, 0.4f}); auto q = b.at({0, 0, 0.7f}, 3.14159f); prop::sofa(b, 2.2f, {0.4f, 0.12f, 0.14f}); });
        d.wall(E_, 13.4f, 0.5f, 0.42f, [&] { prop::vending(b, {0.75f, 0.12f, 0.12f}, "FEAR FUEL"); });
        d.wall(S_, 12.8f, 1.2f, 0, [&] { prop::board(b, 2.6f, 1.6f, "SURVIVORS", {"It can hear you, and it can SEE you.", "Break its line of sight, then hide.", "Squeeze GRIP near a ripped arm? Too late.", "Last three minutes and you win."}); }, 1.9f);
        d.wall(S_, 15.9f, 1.2f, 0, [&] { prop::board(b, 2.6f, 1.6f, "THE MONSTER", {"GRIP a victim to lift them.", "Both hands, pull apart: rip in half.", "One hand on, pull hard: arm or head.", "Trigger opens the jaw. They will scream."}); }, 1.9f);
        d.at(17.6f, 11.4f, 1.2f, 0.2f, [&] { prop::sandbags(b, g); });
        d.many(3, 0.7f, [&] { prop::crate(b, g.range(0.8f, 1.1f), g); }, true);
        d.many(2, 0.9f, [&] { prop::barrier(b); }, true);
        d.many(2, 0.4f, [&] { prop::barrel(b, {0.55f, 0.16f, 0.14f}, true); }, true);
        // the way home: a statue of an ordinary ape
        const vec3 p(11, 0, 13.4f);
        d.taken.push_back({p.x, p.z, 1.3f, 0});
        m.mark("spawn", {11, 0, 8.5f}, 0);
        auto q = b.at(p, 3.14159f);
        b.lathe({0, 0, 0}, {{1.2f, 0}, {1.2f, 0.14f}, {1.0f, 0.2f}, {0.9f, 0.45f}, {0.85f, 0.5f}, {0, 0.5f}}, 28, Mat(M_PANEL, vec3(0.7f, 0.68f, 0.62f), 0.1f, 1.2f));
        b.cbox({0, 0.25f, 0}, {0.75f, 0.25f, 0.75f});
        b.torus({0, 0.2f, 0}, Y, 1.05f, 0.025f, 30, 5, Glow({0.4f, 1.0f, 0.55f}, 4));
        { auto h = b.at({0, 0.3f, 0.99f}, 0, -0.3f); b.box({0, 0, 0}, {0.5f, 0.1f, 0.02f}, Mat(M_GOLD, vec3(0.8f), 0.8f, 0.8f), 0.01f); b.text("REGULAR", {0, 0, 0.024f}, X, Y, 0.09f, vec3(0.06f, 0.05f, 0.02f), 0, 0, true); }
        m.mark("home", p + Y * 0.5f, 3.14159f);
        m.mark("homepanel", {p.x + 2.3f, 1.35f, p.z - 0.5f}, -2.9f);
        m.spotAt({p.x, d.R.h - 0.6f, p.z - 2.6f}, glm::normalize(vec3(0, -3.6f, 2.4f)), 0.86f, {0.8f, 1.0f, 0.85f}, 12, 9);
        for (int i = 0; i < kDens; ++i) {   // the names over their doors
            auto q = b.at({denDoor[i], 0, 16 - kWall - 0.04f}, 3.14159f);
            b.box({0, 3.25f, 0}, {1.15f, 0.22f, 0.02f}, Mat(M_PLAIN, vec3(0.03f)), 0.01f);
            b.text(kDenNames[i], {0, 3.25f, 0.03f}, X, Y, 0.24f, denCol[i], 2.5f);
        }
    }
    for (int i = 0; i < kDens; ++i) {
        Dresser d(m, den[i]);
        const float cx = (denX[i] + denX[i + 1]) / 2;
        const vec3 p(cx, 0, 20.8f);
        d.taken.push_back({p.x, p.z, 1.3f, 0});
        {
            auto q = b.at(p, 3.14159f);
            b.lathe({0, 0, 0}, {{1.2f, 0}, {1.2f, 0.12f}, {1.0f, 0.18f}, {0.9f, 0.4f}, {0.85f, 0.45f}, {0, 0.45f}}, 28, Mat(M_PANEL, vec3(0.35f, 0.33f, 0.36f), 0.3f, 1.2f));
            b.cbox({0, 0.22f, 0}, {0.75f, 0.23f, 0.75f});
            b.torus({0, 0.18f, 0}, Y, 1.05f, 0.025f, 30, 5, Glow(denCol[i], 3));
        }
        {
            auto q = b.at({cx, 0, 23 - kWall - 0.03f}, 3.14159f);
            b.text(kDenNames[i], {0, 2.55f, 0}, X, Y, 0.34f, denCol[i], 2.0f);
            for (int k = -1; k <= 1; k += 2) b.decal({k * 2.2f, 2.0f, 0.01f}, Z, Y, 1.6f, 1.6f, i == 1 ? D_HAND : D_CLAW, vec3(5), 1);
        }
        m.mark("beast", {p.x, 0.45f, p.z}, 3.14159f);
        m.mark("beastpanel", {denX[i] + kWall + 0.08f, 1.45f, 19.2f}, 1.5707963f);
        m.spotAt({p.x, d.R.h - 0.6f, p.z - 2.4f}, glm::normalize(vec3(0, -3.0f, 2.2f)), 0.84f, glm::mix(vec3(1), denCol[i], 0.3f), 11, 8);
        d.many(2, 0.4f, [&] { prop::barrel(b, {0.2f, 0.18f, 0.2f}, true); }, true);
    }
    {
        Dresser d(m, side);
        d.wall(N_, 2.2f, 0.95f, 0.4f, [&] { prop::workbench(b, g); });
        d.wall(N_, 5.6f, 0.8f, 0.24f, [&] { prop::shelf(b, 1.5f, 2.0f, g, 2); });
        d.wall(E_, 5, 2.0f, 0.5f, [&] { prop::console(b, 3.6f, g); });
        d.wall(E_, 5, 1.6f, 0, [&] { prop::screenWall(b, 5, 2, g); }, 2.3f);
        d.wall(S_, 4, 1.4f, 0.26f, [&] { prop::lockers(b, 6, {0.5f, 0.18f, 0.18f}, g); });
        d.at(26, 8.4f, 0.8f, 0, [&] { prop::table(b, 1.6f, 0.9f, prop::Wood); auto q = b.at({0.3f, 0.77f, 0}); prop::plushie(b, {0.6f, 0.12f, 0.14f}, 0.45f, g); });
    }
    m.finish();
}

// The sandbox: one test hall, seven dummies, and every monster for nothing.
void btm::buildSandbox(Map& m) {
    m.name = "Sandbox";
    m.lightFile = "sandbox.olv";
    m.rng = Rng(616);
    m.fog = {0.008f, 0.008f, 0.010f, 0.010f};
    Style s = safeStyle();
    s.floor = Mat(M_TREAD, vec3(0.34f, 0.35f, 0.39f), 0.3f, 2);
    s.wallUp = Mat(M_PANEL, vec3(0.32f, 0.34f, 0.40f), 0.1f, 3);
    s.wallLow = Mat(M_PANEL, vec3(0.42f, 0.32f, 0.07f), 0.1f, 2);
    s.lowH = 1.2f;
    s.ceil = Mat(M_CORRUGATED, vec3(0.32f, 0.33f, 0.36f), 0.2f, 3);
    s.ceiling = CEIL_TRUSS;
    s.lamp = LAMP_HANG;
    s.lampPower = 1.9f;
    s.lampStep = 6;
    s.dirt = 0.3f;
    s.ribs = 0;
    const int hall = m.room("SANDBOX", 0, 0, 18, 18, 6, s, true);
    m.shell();
    Builder& b = m.b;
    Rng& g = m.rng;
    Dresser d(m, hall);
    {
        auto q = b.at({9, 0, kWall + 0.05f}, 0);
        b.text("SANDBOX", {0, 3.6f, 0}, X, Y, 0.8f, {1.0f, 0.8f, 0.2f}, 2.2f);
        b.text("break as many as you like", {0, 2.9f, 0}, X, Y, 0.2f, vec3(0.9f), 1.4f);
    }
    m.mark("spawn", {9, 0, 13}, 0);
    for (int i = 0; i < 7; ++i) {   // where the dummies stand
        const float x = 3.6f + i * 1.8f, z = i % 2 ? 6.2f : 8.0f;
        m.mark("dummy", {x, 0, z}, 0);
        b.torus({x, 0.02f, z}, Y, 0.45f, 0.02f, 26, 5, Glow({1.0f, 0.75f, 0.15f}, 2));
        d.taken.push_back({x, z, 0.8f, 0});
    }
    m.mark("sandpanel", {4.6f, 1.5f, 11.0f}, 1.14f);
    d.taken.push_back({4.6f, 11.0f, 1.3f, 0});
    {
        auto q = b.at({4.6f, 0, 11.0f}, 1.14f);
        b.box({0, 0.35f, -0.08f}, {0.05f, 0.35f, 0.04f}, prop::Dark, 0.01f);
        b.box({0, 0.02f, -0.06f}, {0.35f, 0.02f, 0.22f}, prop::Dark, 0.01f);
    }
    // the way out: the ape statue of the regular game
    const vec3 p(9, 0, 16);
    d.taken.push_back({p.x, p.z, 1.3f, 0});
    {
        auto q = b.at(p, 3.14159f);
        b.lathe({0, 0, 0}, {{1.0f, 0}, {1.0f, 0.12f}, {0.85f, 0.18f}, {0.75f, 0.45f}, {0, 0.45f}}, 28, Mat(M_PANEL, vec3(0.7f, 0.68f, 0.62f), 0.1f, 1.2f));
        b.cbox({0, 0.22f, 0}, {0.65f, 0.23f, 0.65f});
        b.torus({0, 0.18f, 0}, Y, 0.9f, 0.025f, 30, 5, Glow({0.4f, 1.0f, 0.55f}, 4));
    }
    m.mark("home", p + Y * 0.45f, 3.14159f);
    m.mark("homepanel", {p.x + 2.1f, 1.35f, p.z - 0.4f}, -2.9f);
    d.taken.push_back({p.x + 2.1f, p.z - 0.4f, 0.8f, 0});
    d.many(5, 0.7f, [&] { prop::crate(b, g.range(0.8f, 1.1f), g); }, true);
    d.many(4, 0.9f, [&] { prop::barrier(b); }, true);
    d.many(4, 0.4f, [&] { prop::barrel(b, {0.6f, 0.45f, 0.08f}, true); }, true);
    m.finish();
}

void btm::buildArena(Map& m, int which) {
    m.name = kMapNames[which];
    static const char* files[3] = {"arena0.olv", "arena1.olv", "arena2.olv"};
    m.lightFile = files[which];
    m.rng = Rng(900u + (uint32_t)which * 37u);
    std::vector<std::pair<int, void (*)(Dresser&)>> todo;
    auto R = [&](const char* n, float x0, float z0, float x1, float z1, float h, const Style& s, void (*f)(Dresser&)) { todo.push_back({m.room(n, x0, z0, x1, z1, h, s), f}); };
    if (which == 0) {   // ------------------------------------------------------ the toy factory
        m.fog = {0.012f, 0.008f, 0.006f, 0.014f};
        Style t = dangerStyle();
        t.wallUp = Mat(M_WALLPAPER, vec3(1), 0, 2.4f); t.wallLow = Mat(M_WOOD, vec3(0.7f, 0.45f, 0.42f), 0, 1.6f); t.floor = Mat(M_CHECKER, vec3(0.8f), 0, 3);
        t.lamp = LAMP_HANG; t.lampCol = {1.0f, 0.74f, 0.42f}; t.lampPower = 4.2f; t.lampDead = 0.2f; t.stripe = {0.9f, 0.3f, 0.25f}; t.ceil = Mat(M_WOOD, vec3(0.5f), 0, 2); t.gore = 0.3f;
        Style w = t; w.wallUp = Mat(M_BRICK, vec3(0.85f), 0, 2.4f); w.floor = Mat(M_FLOOR, vec3(0.75f, 0.68f, 0.6f), 0, 3); w.ceiling = CEIL_TRUSS; w.lampPower = 6; w.wallLow = Mat(M_BRICK, vec3(0.6f), 0, 2.4f);
        Style h = t; h.floor = Mat(M_WOOD, vec3(0.7f), 0, 2); h.lampPower = 2.4f; h.lampStep = 6;
        Style o = h; o.wallUp = Mat(M_PLAIN, vec3(0.4f, 0.55f, 0.52f), 0, 2);
        R("ASSEMBLY", 16, 14, 36, 32, 7, t, dress::toyline);
        R("STUFFING HALL", 0, 14, 12, 32, 5, t, dress::toyline);
        R("STORE", 40, 8, 56, 34, 7, w, dress::warehouse);
        R("BOILER", 16, 36, 34, 52, 8, w, dress::reactor);
        R("WEST HALL", 12, 8, 16, 40, 3.5f, h, dress::corridor);
        R("EAST HALL", 36, 8, 40, 40, 3.5f, h, dress::corridor);
        R("GALLERY", 0, 4, 56, 8, 4, h, dress::corridor);
        R("DESIGN OFFICE", 16, 8, 36, 14, 3.5f, o, dress::offices);
        R("CANTEEN", 0, 40, 16, 54, 4, o, dress::cafeteria);
        R("PACKING", 34, 40, 52, 54, 5, w, dress::dock);
        m.door(14, 8, true, 2.4f); m.door(38, 8, true, 2.4f); m.door(48, 8, true, 2.0f, 2.4f);
        m.door(12, 22, false, 2.4f, 2.6f); m.door(16, 22, false, 3, 3); m.door(36, 22, false, 3, 3); m.door(40, 22, false, 3, 3);
        m.door(26, 14, true, 2.0f); m.door(16, 11, false); m.door(36, 11, false);
        m.door(14, 40, true, 2.4f, 2.6f); m.door(38, 40, true, 2.4f, 2.6f);
        m.door(16, 46, false, 2.4f, 2.6f); m.door(34, 46, false, 3, 3);
    } else if (which == 1) {   // ------------------------------------------------ the cold ward
        m.fog = {0.008f, 0.013f, 0.016f, 0.022f};
        Style s = dangerStyle();
        s.wallUp = Mat(M_WALLTILE, vec3(0.72f, 0.82f, 0.84f), 0, 1.6f); s.wallLow = Mat(M_WALLTILE, vec3(0.36f, 0.52f, 0.55f), 0, 1.2f); s.floor = Mat(M_TILE, vec3(0.62f, 0.7f, 0.72f), 0, 2.2f);
        s.lampCol = {0.65f, 0.9f, 1.0f}; s.lampPower = 2.2f; s.lampStep = 6; s.lampDead = 0.35f; s.ceil = Mat(M_CEILING, vec3(0.7f, 0.76f, 0.78f), 0, 2.4f); s.ceiling = CEIL_TILES; s.gore = 0.45f; s.stripe = {0.25f, 0.6f, 0.65f}; s.dirt = 0.9f;
        Style red = s; red.lampCol = {1.0f, 0.35f, 0.25f}; red.lamp = LAMP_CAGE;
        Style big = s; big.ceiling = CEIL_PIPES; big.lampPower = 3.2f;
        R("RECEPTION", 18, 0, 38, 12, 5, big, dress::cafeteria);
        R("WARD A", 0, 0, 14, 16, 3.6f, s, dress::medbay);
        R("WARD B", 42, 0, 56, 16, 3.6f, s, dress::medbay);
        R("WEST PASSAGE", 14, 0, 18, 46, 3.4f, s, dress::corridor);
        R("EAST PASSAGE", 38, 0, 42, 46, 3.4f, red, dress::corridor);
        R("THEATRE", 18, 16, 38, 30, 5, big, dress::labs);
        R("CROSSING", 18, 12, 38, 16, 3.4f, s, dress::corridor);
        R("MORGUE", 0, 20, 14, 36, 3.6f, red, dress::containment);
        R("STAFF", 42, 20, 56, 34, 3.6f, s, dress::quarters);
        R("WASHROOMS", 18, 34, 38, 46, 3.6f, s, dress::washroom);
        R("LOWER HALL", 0, 46, 56, 50, 3.4f, s, dress::corridor);
        R("RECORDS", 42, 36, 56, 46, 3.6f, s, dress::offices);
        m.door(18, 6, false, 2.4f, 2.6f); m.door(38, 6, false, 2.4f, 2.6f); m.door(14, 8, false, 2, 2.4f); m.door(42, 8, false, 2, 2.4f);
        m.door(18, 14, false, 2.4f, 2.6f); m.door(38, 14, false, 2.4f, 2.6f); m.door(28, 16, true, 3, 3); m.door(28, 12, true, 2.4f, 2.6f);
        m.door(18, 24, false, 2, 2.4f); m.door(38, 24, false, 2, 2.4f); m.door(14, 28, false, 2.4f, 2.6f); m.door(42, 27, false, 2, 2.4f);
        m.door(18, 40, false, 2, 2.4f); m.door(38, 40, false, 2, 2.4f); m.door(16, 46, true, 2.4f, 2.6f); m.door(40, 46, true, 2.4f, 2.6f); m.door(42, 41, false); m.door(28, 46, true);
    } else {   // ---------------------------------------------------------------- deep storage
        m.fog = {0.012f, 0.011f, 0.009f, 0.012f};
        Style w = dangerStyle();
        w.wallUp = Mat(M_CORRUGATED, vec3(0.62f, 0.6f, 0.52f), 0.2f, 2.4f); w.wallLow = Mat(M_CONCRETE, vec3(0.6f), 0, 2.4f); w.lowH = 2; w.floor = Mat(M_FLOOR, vec3(0.72f, 0.7f, 0.66f), 0, 3);
        w.ceiling = CEIL_TRUSS; w.ceil = Mat(M_CORRUGATED, vec3(0.45f), 0.2f, 2); w.lamp = LAMP_HANG; w.lampPower = 8; w.lampStep = 8; w.lampCol = {1.0f, 0.86f, 0.6f}; w.lampDead = 0.2f; w.stripe = {0.95f, 0.7f, 0.1f};
        Style c = dangerStyle(); c.lampCol = {1.0f, 0.8f, 0.5f}; c.lamp = LAMP_CAGE; c.lampPower = 2.4f; c.lampStep = 6; c.lampDead = 0.2f;
        Style v = c; v.wallUp = v.wallLow = Mat(M_METAL, vec3(0.5f), 0.5f, 2.4f); v.floor = Mat(M_TREAD, vec3(0.6f), 0.4f, 1.4f);
        R("HALL ONE", 0, 6, 26, 30, 8.5f, w, dress::warehouse);
        R("HALL TWO", 30, 6, 58, 28, 8.5f, w, dress::warehouse);
        R("SPINE", 26, 2, 30, 52, 4, c, dress::corridor);
        R("DOCK", 30, 32, 46, 50, 6, w, dress::dock);
        R("STRONGROOM", 46, 32, 58, 44, 4, v, dress::vault);
        R("SORTING", 4, 34, 26, 50, 5, c, dress::servers);
        R("SERVICE WAY", 30, 28, 58, 32, 3.6f, c, dress::corridor);
        R("CRAWLWAY", 0, 30, 26, 34, 3.4f, c, dress::corridor);
        R("NORTH RUN", 0, 2, 26, 6, 3.6f, c, dress::corridor);
        R("NORTH TURN", 30, 2, 58, 6, 3.6f, c, dress::corridor);
        m.door(26, 18, false, 3.4f, 3.2f); m.door(30, 16, false, 3.4f, 3.2f); m.door(26, 4, false, 2.4f, 2.6f); m.door(30, 4, false, 2.4f, 2.6f);
        m.door(10, 6, true, 3, 3); m.door(46, 6, true, 3, 3); m.door(26, 32, false, 2.4f, 2.6f); m.door(30, 30, false, 2.4f, 2.6f);
        m.door(12, 30, true, 3, 3); m.door(16, 34, true, 2.4f, 2.6f); m.door(26, 44, false, 2.4f, 2.6f); m.door(30, 42, false, 3, 3);
        m.door(38, 32, true, 3, 3); m.door(48, 28, true, 3, 3); m.door(52, 32, true, 2.4f, 2.6f); m.door(46, 38, false, 2.4f, 2.6f);
    }
    m.shell();
    for (auto& [id, f] : todo) { Dresser d(m, id); d.loot = 0; f(d); const float a = d.r.w() * d.r.d(); const int dead = a > 260 ? 2 : m.rng.chance(a > 80 ? 0.8f : 0.4f) ? 1 : 0; const bool hung = which == 1 && a > 60 && a < 160 && m.rng.chance(0.4f); d.details(dead, hung); }
    m.loot.clear();
    m.finish();
}

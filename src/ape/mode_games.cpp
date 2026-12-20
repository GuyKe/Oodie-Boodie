#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/bots.h"
#include "ape/enemy.h"
#include "ape/modes.h"
#include "ape/monsters.h"

using glm::vec3;

// Ape Games: five elimination rounds in five rooms. Red Light Green Light, Jump Rope, Glass Bridge, Hide and Seek, The Final Fight.
// Everybody else in the room is an AI ape and the losers do not get up again.
namespace {
constexpr int kRoundsTotal = 5;
const char* const kRoundName[kRoundsTotal] = {"RED LIGHT, GREEN LIGHT", "JUMP ROPE", "THE GLASS BRIDGE", "HIDE AND SEEK", "THE FINAL FIGHT"};
const char* const kRoundHint[kRoundsTotal] = {"MOVE ON GREEN. FREEZE ON RED.", "JUMP THE ROPE. TWELVE TIMES.", "ONE PANEL IN EACH PAIR WILL BREAK.", "DON'T LET THE WARDEN FIND YOU.", "ONE APE LEAVES."};
vec3 arenaOrigin(int r) { return zoneOrigin(Z_GAMES) + vec3(-160.0f + r * 80.0f, 0, 0); }

class GamesMode : public Mode {
public:
    const char* name() const override { return "Ape Games"; }
    int zone() const override { return Z_GAMES; }
    int door() const override { return D_GAMES; }
    int musicId() const override { return MUS_GAMES; }

    void buildMap() override {
        map_ = MapData();
        Geo g(&map_.mesh);
        Rng rng(31);
        for (int r = 0; r < kRoundsTotal; ++r) {
            const vec3 O = arenaOrigin(r);
            g.b.setTransform(glm::translate(glm::mat4(1.0f), O));
            const size_t l0 = g.lights.size();
            switch (r) {
            case 0: redLight(g); break;
            case 1: rope(g); break;
            case 2: bridge(g); break;
            case 3: hideSeek(g, rng); break;
            default: fight(g); break;
            }
            for (size_t i = l0; i < g.lights.size(); ++i) g.lights[i].pos += O;
        }
        g.b.setTransform(glm::mat4(1.0f));
        map_.take(g);
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        rng_ = Rng(c.rng ? c.rng->next() : 5u);
        round_ = 0;
        c.items->clear();
        c.gore->clear();
        startRound(c);
        won_all_ = false;
    }

    bool takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& i) override {
        if (!dirty_) return false;
        dirty_ = false;
        DecorMesh scratch;
        DecorBuilder b(&scratch);
        if (round_ == 2) {
            const vec3 O = arenaOrigin(2);
            for (int r = 0; r < kPairs; ++r) for (int s = 0; s < 2; ++s) if (!broken_[r][s]) b.colliderBox(O + panelPos(r, s) + vec3(0, -0.1f, 0), {1.1f, 0.1f, 1.1f}, 0);
        }
        p = b.collisionPositions();
        i = b.collisionIndices();
        return true;
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) return;
        roundT_ += c.dt;
        banner_ = std::max(0.0f, banner_ - c.dt);
        flash_ = std::max(0.0f, flash_ - c.dt);
        speed_ = glm::length(flat(c.head - prevHead_)) / std::max(c.dt, 1e-4f);
        prevHead_ = c.head;
        fwd_ = c.fwd;
        switch (round_) {
        case 0: updRed(c); break;
        case 1: updRope(c); break;
        case 2: updBridge(c); break;
        case 3: updHide(c); break;
        default: updFight(c); break;
        }
        for (Bot& b : bots_) if (b.dead && b.deadT < 9) b.deadT += c.dt;
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        const vec3 O = arenaOrigin(std::min(round_, kRoundsTotal - 1));
        switch (round_) {
        case 0: drawRed(b, O, eye, time); break;
        case 1: drawRope(b, O, time); break;
        case 2: drawBridge(b, O); break;
        case 3: drawHide(b, O, time); break;
        default: drawFight(b, O, time); break;
        }
        for (const Bot& bt : bots_) if (!bt.dead) { ApeFigure f = bt.ape.fig; f.mouth = bt.mouth; drawApe(b, f, eye); }
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, std::string("ROUND ") + std::to_string(round_ + 1) + ": " + kRoundName[round_], kRoundHint[round_], DC_PINK, std::min(1.0f, banner_));
        if (flash_ > 0) drawBanner(b, eye, fwd_, flashText_, "", flashColor_, std::min(1.0f, flash_));
        if (phase_ == P_DYING && !won_) drawBanner(b, eye, fwd_, "ELIMINATED", "", DC_RED, 1.0f);
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "CHAMPION", "", DC_GOLD, 1.0f);
    }

    std::vector<std::string> hud(const vec3&) const override {
        char s[64];
        std::vector<std::string> l = {kRoundName[std::min(round_, 4)]};
        std::snprintf(s, sizeof s, "ROUND %d / %d", round_ + 1, kRoundsTotal);
        l.push_back(s);
        int alive = 1;
        for (const Bot& b : bots_) alive += !b.dead;
        std::snprintf(s, sizeof s, "APES LEFT %d", alive);
        l.push_back(s);
        if (round_ == 0) l.push_back(red_ ? "RED  - FREEZE" : "GREEN - GO");
        if (round_ == 0) { std::snprintf(s, sizeof s, "TIME %d", (int)std::max(0.0f, 75.0f - roundT_)); l.push_back(s); }
        if (round_ == 1) { std::snprintf(s, sizeof s, "JUMPS %d / 12", ropeCount_); l.push_back(s); }
        if (round_ == 2) { std::snprintf(s, sizeof s, "PAIR %d / %d", std::min(kPairs, bridgeRow_ + 1), kPairs); l.push_back(s); }
        if (round_ == 3) { std::snprintf(s, sizeof s, "HIDE %d", (int)std::max(0.0f, 55.0f - roundT_)); l.push_back(s); }
        if (round_ == 4) { std::snprintf(s, sizeof s, "YOU %d  THEM %d", (int)hp_, (int)std::max(0.0f, champ_.hp)); l.push_back(s); }
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = round_ == 3 ? 0.65f : 0.3f;
        s.clear = glm::vec4(0.04f, 0.05f, 0.08f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    bool darkFlashlight() const override { return round_ == 3; }

private:
    static constexpr int kPairs = 7;
    struct Bot { BotApe ape; bool dead = false, safe = false; float deadT = 0, speed = 3, wait = 0, mouth = 0, skill = 0.5f; int lane = 0, row = 0; vec3 target{0}; bool still = false; };
    static vec3 panelPos(int r, int s) { return vec3(s ? 1.6f : -1.6f, 0.0f, 14.0f - r * 4.0f); }

    // ---------- arenas ----------
    void redLight(Geo& g) {
        const float W = 8, Z0 = -24, Z1 = 24, H = 9;
        g.floorSlab(-W, Z0, W, Z1, 0, DC_SAND);
        g.ceilingSlab(-W, Z0, W, Z1, H, DC_SKY, 0.3f);
        g.wall({-W, 0, Z0}, {-W, 0, Z1}, H, 0.5f, DC_MINT, {}, DC_PINK);
        g.wall({W, 0, Z0}, {W, 0, Z1}, H, 0.5f, DC_MINT, {}, DC_PINK);
        g.wall({-W, 0, Z0}, {W, 0, Z0}, H, 0.5f, DC_PINK, {}, DC_WHITE);
        g.wall({-W, 0, Z1}, {W, 0, Z1}, H, 0.5f, DC_PINK, {}, DC_WHITE);
        for (int i = 0; i < 6; ++i) g.deco({0, 6.0f + (i % 2) * 0.0f, Z0 + 0.3f}, {W, 0.18f, 0.02f}, i % 2 ? DC_WHITE : DC_CREAM, 0);
        g.hazardStripe({-W + 0.5f, 0, 20}, {W - 0.5f, 0, 20}, 0.3f);
        g.deco({0, 0.01f, -19.0f}, {W - 0.3f, 0.005f, 0.25f}, DC_RED, 0, true);
        g.b.textCentered("START", {0, 3.2f, 23.7f}, {-1, 0, 0}, {0, 1, 0}, 0.18f, DC_GREEN, true);
        for (float z = -20; z <= 20; z += 10) { g.lamp({-5, 7.0f, z}, 14.0f, {1.0f, 0.95f, 0.85f}, 0.95f, 1); g.lamp({5, 7.0f, z}, 14.0f, {1.0f, 0.95f, 0.85f}, 0.95f, 1); g.deco({-5, H - 0.1f, z}, {0.5f, 0.05f, 0.5f}, DC_WHITE, 0, true); g.deco({5, H - 0.1f, z}, {0.5f, 0.05f, 0.5f}, DC_WHITE, 0, true); }
        // painted trees along the walls
        for (float z = -18; z <= 18; z += 9) for (int s = -1; s <= 1; s += 2) { g.deco({s * (W - 0.3f), 1.3f, z}, {0.12f, 1.3f, 0.12f}, DC_BROWN, 0); g.deco({s * (W - 0.4f), 3.3f, z}, {0.2f, 1.1f, 1.3f}, DC_GREEN, 0); }
        g.solid({0, 0.4f, -22.5f}, {2.4f, 0.4f, 1.0f}, DC_PINK, 0);
    }
    void rope(Geo& g) {
        const float R = 11, H = 9;
        g.floorSlab(-R, -R, R, R, 0, DC_TILE);
        g.ceilingSlab(-R, -R, R, R, H, DC_NAVY, 0.3f);
        for (int s = 0; s < 4; ++s) { const float a = s * 1.5708f; g.wall({std::cos(a) * R - std::sin(a) * R, 0, std::sin(a) * R + std::cos(a) * R}, {std::cos(a) * R + std::sin(a) * R, 0, std::sin(a) * R - std::cos(a) * R}, H, 0.5f, DC_NAVY, {}, DC_PINK); }
        g.solid({0, 1.2f, 0}, {0.35f, 1.2f, 0.35f}, DC_PINK, 0);
        g.deco({0, 2.5f, 0}, {0.5f, 0.15f, 0.5f}, DC_YELLOW, 0, true);
        for (int i = 0; i < 16; ++i) { const float a = i * 0.3927f; g.deco({std::cos(a) * 9.0f, 0.01f, std::sin(a) * 9.0f}, {0.4f, 0.005f, 0.07f}, DC_WHITE, -a + 1.5708f, true); }
        for (float a = 0; a < 6.28f; a += 1.0472f) g.lamp({std::cos(a) * 7, 6.5f, std::sin(a) * 7}, 12.0f, {1.0f, 0.8f, 0.9f}, 0.9f, 1);
        g.b.textCentered("JUMP", {0, 4.0f, -10.7f}, {1, 0, 0}, {0, 1, 0}, 0.3f, DC_YELLOW, true);
    }
    void bridge(Geo& g) {
        const float H = 16;
        g.solid({0, -0.5f, 21.5f}, {7, 0.5f, 4.5f}, DC_METAL, 0);
        g.solid({0, -0.5f, -17.0f}, {7, 0.5f, 5.0f}, DC_METAL, 0);
        g.solid({0, -13.0f, 2.0f}, {9, 0.5f, 26}, DC_CONCRETE_DK, 0);
        for (int s = -1; s <= 1; s += 2) { g.wall({s * 9.0f, -13, -24}, {s * 9.0f, -13, 27}, H + 13, 0.5f, DC_TILE_DK, {}, DC_METAL_DK); }
        g.wall({-9, -13, -24}, {9, -13, -24}, H + 13, 0.5f, DC_TILE_DK); g.wall({-9, -13, 27}, {9, -13, 27}, H + 13, 0.5f, DC_TILE_DK);
        g.ceilingSlab(-9, -24, 9, 27, H, DC_CONCRETE_DK);
        for (float z = -20; z <= 24; z += 7) { g.lamp({0, H - 1.5f, z}, 16.0f, {0.8f, 0.9f, 1.0f}, 0.9f, 1); g.deco({0, H - 0.2f, z}, {2.0f, 0.1f, 0.3f}, DC_WHITE, 0, true); }
        for (float z = -8; z < 20; z += 10) for (int s = -1; s <= 1; s += 2) g.deco({s * 4.5f, -9, z}, {0.2f, 4.0f, 0.2f}, DC_RUST, 0);   // spikes of rebar far below
        for (int i = 0; i < 20; ++i) { const float x = -8 + (i % 5) * 4, z = -20 + (i / 5) * 12; g.deco({x, -12.4f, z}, {0.15f, 0.7f, 0.15f}, DC_METAL_DK, 0); g.deco({x, -12.0f, z}, {0.35f, 0.04f, 0.35f}, DC_BLOOD, 0); }
        g.lamp({0, -10.0f, 2.0f}, 22.0f, {1.0f, 0.2f, 0.15f}, 0.9f, 2);
        g.b.textCentered("DON'T LOOK DOWN", {0, 4.0f, 25.8f}, {-1, 0, 0}, {0, 1, 0}, 0.12f, DC_RED, true);
    }
    void hideSeek(Geo& g, Rng& rng) {
        const float R = 19, H = 7;
        g.floorSlab(-R, -R, R, R, 0, DC_CONCRETE);
        g.ceilingSlab(-R, -R, R, R, H, DC_CONCRETE_DK, 0.3f);
        for (int s = 0; s < 4; ++s) { const float a = s * 1.5708f; g.wall({std::cos(a) * R - std::sin(a) * R, 0, std::sin(a) * R + std::cos(a) * R}, {std::cos(a) * R + std::sin(a) * R, 0, std::sin(a) * R - std::cos(a) * R}, H, 0.5f, DC_TILE_DK, {}, DC_METAL_DK); }
        for (int i = 0; i < 20; ++i) {
            const float x = rng.range(-16.0f, 16.0f), z = rng.range(-16.0f, 16.0f);
            if (std::fabs(x) < 3 && std::fabs(z) > 12) continue;
            if (rng.chance(0.5f)) g.crate({x, 0, z}, rng.range(1.2f, 2.0f), rng.range(0, 3.14f), rng.chance(0.5f) ? DC_PINK : DC_CYAN);
            else g.solid({x, 1.2f, z}, {rng.range(0.4f, 1.6f), 1.2f, rng.range(0.4f, 1.6f)}, rng.chance(0.5f) ? DC_MINT : DC_LAVENDER, rng.range(0, 3.14f));
        }
        for (float a = 0; a < 6.28f; a += 1.5708f) g.lamp({std::cos(a) * 10, 5.0f, std::sin(a) * 10}, 11.0f, {1.0f, 0.5f, 0.4f}, 0.7f, 1, 0.5f);
        g.b.textCentered("DON'T BE FOUND", {0, 3.0f, -18.6f}, {1, 0, 0}, {0, 1, 0}, 0.1f, DC_RED, true);
        g.solid({0, 0.3f, 17.0f}, {2.0f, 0.3f, 1.0f}, DC_PINK, 0);
    }
    void fight(Geo& g) {
        const float R = 13, H = 11;
        g.floorSlab(-R, -R, R, R, 0, DC_SAND);
        g.ceilingSlab(-R, -R, R, R, H, DC_NAVY, 0.3f);
        for (int s = 0; s < 4; ++s) { const float a = s * 1.5708f; g.wall({std::cos(a) * R - std::sin(a) * R, 0, std::sin(a) * R + std::cos(a) * R}, {std::cos(a) * R + std::sin(a) * R, 0, std::sin(a) * R - std::cos(a) * R}, H, 0.5f, DC_NAVY, {}, DC_GOLD); }
        for (int i = 0; i < 24; ++i) { const float a = i * 0.2618f; g.deco({std::cos(a) * 9.5f, 0.01f, std::sin(a) * 9.5f}, {0.5f, 0.005f, 0.08f}, DC_RED, -a + 1.5708f, true); }
        g.deco({0, 0.012f, 0}, {1.2f, 0.004f, 1.2f}, DC_RED, 0, true);
        for (float a = 0; a < 6.28f; a += 0.7854f) g.pillar({std::cos(a) * 11.5f, 0, std::sin(a) * 11.5f}, 10.0f, 0.4f, DC_GOLD, DC_METAL);
        for (float a = 0.4f; a < 6.28f; a += 1.5708f) g.lamp({std::cos(a) * 5, 9.0f, std::sin(a) * 5}, 16.0f, {1.0f, 0.8f, 0.5f}, 1.1f, 1);
        g.lamp({0, 8.0f, 0}, 18.0f, {1.0f, 0.9f, 0.8f}, 0.9f, 1);
        g.b.textCentered("THE FINAL FIGHT", {0, 5.5f, 12.5f}, {-1, 0, 0}, {0, 1, 0}, 0.12f, DC_GOLD, true);
    }

    // ---------- rounds ----------
    void startRound(ModeCtx& c) {
        const vec3 O = arenaOrigin(round_);
        roundT_ = 0;
        banner_ = 4.0f;
        bots_.clear();
        dirty_ = true;
        prevHead_ = c.head;
        ensureNav(round_);
        c.gore->clear();
        const int nBots = round_ == 4 ? 0 : round_ == 3 ? 5 : round_ == 2 ? 3 : round_ == 1 ? 5 : 8;
        for (int i = 0; i < nBots; ++i) {
            Bot b;
            b.ape.fig.look = botLook(i);
            b.skill = rng_.range(0.3f, 0.95f);
            b.speed = rng_.range(2.6f, 4.6f);
            vec3 p;
            if (round_ == 0) p = O + vec3(-6.5f + i * 1.8f, 0, 21.5f + rng_.range(0.0f, 1.5f));
            else if (round_ == 1) { const float a = rng_.range(0, 6.28f), r = rng_.range(3.0f, 8.0f); p = O + vec3(std::cos(a) * r, 0, std::sin(a) * r); }
            else if (round_ == 2) p = O + vec3(-4.0f + i * 3.0f, 0, 22.0f);
            else p = O + vec3(rng_.range(-14.0f, 14.0f), 0, rng_.range(-14.0f, 14.0f));
            b.ape.place(p, round_ == 0 ? 3.14159f : rng_.range(0, 6.28f));
            b.ape.fig.useHands = false;
            b.wait = 1.5f + i * 1.7f;
            b.target = p;
            bots_.push_back(b);
        }
        vec3 start = O;
        switch (round_) {
        case 0: start = O + vec3(0, 0, 21.5f); break;
        case 1: start = O + vec3(4, 0, 0); break;
        case 2: start = O + vec3(0, 0, 22); break;
        case 3: start = O + vec3(0, 0, 16.5f); break;
        default: start = O + vec3(0, 0, 8); break;
        }
        c.teleport(start);
        resetRoundState(c);
        c.music(musicId());
    }
    void resetRoundState(ModeCtx& c) {
        const vec3 O = arenaOrigin(round_);
        red_ = false; lightT_ = 3.5f; graceT_ = 0; headTurn_ = 0;
        ropeAng_ = 0; ropeCount_ = 0; ropePrev_ = 0; ropeDir_ = 1;
        bridgeRow_ = 0;
        for (int r = 0; r < kPairs; ++r) { broken_[r][0] = broken_[r][1] = false; fragile_[r] = rng_.i(2); }
        champ_ = Enemy();
        hp_ = 100;
        hurtCd_ = 0;
        warden_.pos = O + vec3(0, 0, -14);
        warden_.yaw = 0; warden_.state = 0; warden_.chase = 0;
        warden_.target = warden_.pos;
        spotted_ = 0;
        if (round_ == 4) { champ_.place(E_INFECTED, O + vec3(0, 0, -5), 0); champ_.hp = 170; champ_.body.fig.look.fur = DC_FUR_GOLD; champ_.body.fig.look.helmet = false; champ_.body.fig.look.glowEyes = true; champ_.body.fig.scale = 1.4f; }
        (void)c;
    }
    void ensureNav(int r) {
        if (navBuilt_[r]) return;
        navBuilt_[r] = true;
        if (r != 3) return;
        const vec3 O = arenaOrigin(3);
        cw_.setMesh(map_.colPos, map_.colIdx);
        nav3_.clear();
        buildGridNav(nav3_, cw_, O + vec3(-17, 0, -17), O + vec3(17, 0, 17), 2.5f, 0.0f);
        nav3_.autoLink(cw_, 3.6f, 0.22f, 0.7f);
    }

    void nextRound(ModeCtx& c, bool lastWon) {
        (void)lastWon;
        c.prog->quest(Q_GAMES_ROUNDS);
        c.prog->stat(Progress::S_GAMES);
        report_.xp += 45 + round_ * 15;
        report_.scraps += 25 + round_ * 10;
        c.sfxUi(SND_LEVELUP, 0.9f);
        ++round_;
        if (round_ >= kRoundsTotal) {
            report_.won = true;
            report_.title = "APE GAMES CHAMPION";
            report_.xp += 150;
            report_.scraps += 100;
            report_.research = 12;
            report_.lines = {"ALL FIVE ROUNDS SURVIVED", "THE LAST APE STANDING"};
            round_ = kRoundsTotal - 1;
            finish(c, true);
            return;
        }
        startRound(c);
    }
    void eliminated(ModeCtx& c, const char* why, const vec3& by) {
        report_.won = false;
        report_.title = "ELIMINATED";
        report_.research = round_ >= 2 ? 3 : 0;
        report_.lines = {std::string("ROUND ") + std::to_string(round_ + 1) + ": " + kRoundName[round_], why, "ROUNDS WON: " + std::to_string(round_)};
        die(c, why, by);
        c.sfxUi(SND_SHOT, 1.0f);
    }
    void killBot(ModeCtx& c, Bot& b, const vec3& vel, int sfx) {
        if (b.dead) return;
        b.dead = true;
        c.gore->burst(b.ape.fig, vel);
        c.sfx(sfx, b.ape.fig.pos, 1.0f);
        c.sfx(SND_SQUELCH, b.ape.fig.pos, 0.8f);
        c.sfx(SND_SCREAM_A, b.ape.fig.pos, 0.7f);
    }
    void flash(const std::string& t, int col) { flashText_ = t; flashColor_ = col; flash_ = 1.6f; }

    // ---- 1: red light, green light ----
    void updRed(ModeCtx& c) {
        const vec3 O = arenaOrigin(0);
        const float dt = c.dt;
        lightT_ -= dt;
        if (lightT_ <= 0) {
            red_ = !red_;
            lightT_ = red_ ? rng_.range(2.4f, 4.0f) : rng_.range(2.6f, 5.0f);
            graceT_ = 0.45f;
            c.sfxUi(red_ ? SND_CLICK : SND_DOLL, 0.9f);
            if (!red_) c.sfxUi(SND_GO, 0.5f);
        }
        headTurn_ = approach(headTurn_, red_ ? 1.0f : 0.0f, dt * (red_ ? 5.0f : 2.0f));
        graceT_ = std::max(0.0f, graceT_ - dt);
        if (red_ && graceT_ <= 0 && speed_ > 0.85f) {
            fwd_ = flat(O + vec3(0, 0, -21) - c.head);
            eliminated(c, "YOU MOVED ON RED", O + vec3(0, 4, -21));
            c.gore->blood(c.head + c.fwd * 0.3f, vec3(0, 0.2f, 0), 70, 4.0f, 0.9f);
            return;
        }
        if (roundT_ > 75.0f) { fwd_ = c.fwd; eliminated(c, "OUT OF TIME", O + vec3(0, 4, -21)); return; }
        for (Bot& b : bots_) {
            if (b.dead) continue;
            const vec3 p = b.ape.nav.pos;
            if (p.z < O.z - 19.0f) { b.safe = true; continue; }
            b.wait -= dt;
            bool go = b.wait <= 0 && !b.safe;
            if (red_) {
                if (graceT_ <= 0 && !b.still && b.speed > 0 && go && rng_.f() > b.skill + 0.2f) { if (graceT_ <= 0 && rng_.chance(dt * 8.0f)) { killBot(c, b, vec3(0, 1, -2), SND_SHOT); continue; } }
                if (rng_.chance(dt * 3.0f * b.skill)) b.still = true;
            } else if (rng_.chance(dt * 1.5f)) b.still = false;
            if (red_ && b.still) { b.ape.speed = 0; continue; }
            if (go && !b.safe) {
                const vec3 np = p + vec3(0, 0, -b.speed * dt);
                b.ape.nav.pos = np;
                b.ape.fig.yaw = 3.14159f;
                float ph = b.ape.phase;
                b.ape.speed = glm::mix(b.ape.speed, b.speed, 0.2f);
                b.ape.fig.pos = np + vec3(0, 0.62f, 0);
                apeGait(b.ape.fig, 0, b.ape.speed, ph, dt);
                b.ape.phase = ph;
            }
        }
        if (c.head.z < O.z - 18.6f && phase_ == P_PLAY) nextRound(c, true);
    }
    void drawRed(DecorBuilder& b, const vec3& O, const vec3& eye, float time) const {
        drawMonster(b, M_DOLL, O + vec3(0, 0, -21.0f), 0.0f, time, headTurn_, red_ ? 1.0f : 0.0f);
        // a rigged light: the doll's colour
        b.box(O + vec3(0, 8.4f, -23.4f), {3.0f, 0.4f, 0.1f}, 0, red_ ? DC_NEON_RED : DC_GREEN, true);
        b.textCentered(red_ ? "RED LIGHT" : "GREEN LIGHT", O + vec3(0, 8.4f, -23.28f), vec3(1, 0, 0), vec3(0, 1, 0), 0.1f, DC_WHITE, true);
        (void)eye;
    }

    // ---- 2: jump rope ----
    void updRope(ModeCtx& c) {
        const vec3 O = arenaOrigin(1);
        const float dt = c.dt;
        if (roundT_ < 3.0f) return;     // a few seconds to get ready before the rope starts
        const float w = 1.1f + 0.14f * ropeCount_;
        ropeAng_ += ropeDir_ * w * dt;
        // each time the beam crosses the player's bearing
        const vec3 rel = c.head - O;
        const float bearing = std::atan2(rel.z, rel.x);
        float d = ropeAng_ - bearing;
        d = std::remainder(d, 6.2832f);
        const float rad = std::hypot(rel.x, rel.z);
        const bool crossing = std::fabs(d) < 0.12f + 0.4f / std::max(rad, 1.0f) * 0.2f;
        const float clearance = c.head.y - 0.0f;
        if (crossing && rad < 9.8f && rad > 0.5f) {
            if (!inBeam_) { inBeam_ = true; beamClear_ = clearance; }
            beamClear_ = std::max(beamClear_, clearance);
            if (clearance < 1.35f) { hitT_ += dt; if (hitT_ > 0.05f) { fwd_ = c.fwd; eliminated(c, "THE ROPE GOT YOU", c.head); c.gore->blood(c.head, vec3(ropeDir_ * -std::sin(ropeAng_), 0.3f, ropeDir_ * std::cos(ropeAng_)), 80, 5.0f, 0.9f); c.gore->gib(G_HEAD, c.head + vec3(0, 0.1f, 0), vec3(0, 2, 0) + vec3(std::cos(ropeAng_), 0, std::sin(ropeAng_)) * 3.0f, botLook(0), 1.0f, 3.0f); return; } }
        } else {
            if (inBeam_) { inBeam_ = false; if (beamClear_ >= 1.35f) flash("CLEARED", DC_GREEN); hitT_ = 0; }
        }
        // count full turns of the beam
        const float turns = std::fabs(ropeAng_) / 3.14159f;     // a beam is double-ended: two passes per turn
        const int passes = (int)turns;
        if (passes > ropePrev_) {
            ropePrev_ = passes;
            ropeCount_ = passes;
            c.sfxUi(SND_ROPE, 0.8f, 0.9f + 0.05f * ropeCount_);
            c.haptic(-1, 0.2f);
            if (rng_.chance(0.25f)) ropeDir_ = -ropeDir_;
            for (Bot& b : bots_) if (!b.dead && rng_.chance(0.05f + 0.025f * ropeCount_ - 0.05f * b.skill)) {
                const vec3 dir = vec3(-std::sin(ropeAng_), 0, std::cos(ropeAng_)) * (float)ropeDir_;
                killBot(c, b, dir * 6.0f + vec3(0, 3, 0), SND_HIT);
            }
            if (ropeCount_ >= 12) nextRound(c, true);
        }
        // bots mill about
        for (Bot& b : bots_) if (!b.dead) { b.ape.fig.lookAt = c.head; b.ape.fig.pos = b.ape.nav.pos + vec3(0, 0.62f, 0) + vec3(0, std::max(0.0f, std::sin(c.time * 5.0f + b.skill * 9.0f)) * 0.5f * (b.skill > 0.5f ? 1.0f : 0.3f), 0); }
    }
    void drawRope(DecorBuilder& b, const vec3& O, float time) const {
        const vec3 dir(std::cos(ropeAng_), 0, std::sin(ropeAng_));
        const vec3 a = O + dir * 0.4f + vec3(0, 0.2f, 0), e = O + dir * 10.5f + vec3(0, 0.2f, 0);
        b.capsule(a, e, 0.07f, DC_NEON_RED, 8, true);
        b.capsule(O - dir * 0.4f + vec3(0, 0.2f, 0), O - dir * 10.5f + vec3(0, 0.2f, 0), 0.07f, DC_NEON_RED, 8, true);
        for (int s = -1; s <= 1; s += 2) for (int k = 1; k < 8; ++k) b.box(O + dir * (s * k * 1.3f) + vec3(0, 0.22f, 0), {0.1f, 0.1f, 0.1f}, 0, DC_YELLOW, true);
        (void)time;
    }

    // ---- 3: glass bridge ----
    void updBridge(ModeCtx& c) {
        const vec3 O = arenaOrigin(2);
        const float dt = c.dt;
        // bots go first
        for (Bot& b : bots_) {
            if (b.dead || b.safe) continue;
            b.wait -= dt;
            if (b.wait > 0) continue;
            b.row = b.row;
            b.wait = rng_.range(2.0f, 3.2f);
            const int r = b.lane;   // next pair
            if (r >= kPairs) { b.safe = true; b.ape.place(O + vec3(-3 + b.skill * 6, 0, -16.0f), 0); continue; }
            const int pick = rng_.i(2);
            const vec3 pp = O + panelPos(r, pick);
            b.lane++;
            if (broken_[r][pick]) { b.lane--; b.wait = 0.5f; continue; }
            b.ape.place(pp, 3.14159f);
            b.ape.fig.pos = pp + vec3(0, 0.62f, 0);
            if (pick == fragile_[r]) { breakPanel(c, r, pick); killBot(c, b, vec3(0, -1, 0), SND_GLASS); b.ape.fig.pos = vec3(pp.x, -4, pp.z); }
        }
        // you
        const vec3 rel = c.head - O;
        for (int r = 0; r < kPairs; ++r) for (int s = 0; s < 2; ++s) {
            if (broken_[r][s]) continue;
            const vec3 pp = panelPos(r, s);
            const float dx = std::fabs(rel.x - pp.x), dz = std::fabs(rel.z - pp.z);
            bool on = dx < 1.15f && dz < 1.15f && rel.y > 0.0f && rel.y < 2.4f;
            for (int h = 0; h < 2 && !on; ++h) { const vec3 hp = c.hands[h].pos - O; on = std::fabs(hp.x - pp.x) < 1.1f && std::fabs(hp.z - pp.z) < 1.1f && hp.y < 0.25f && hp.y > -0.2f; }
            if (on && s == fragile_[r]) { breakPanel(c, r, s); noise_ = true; }
            if (on) bridgeRow_ = std::max(bridgeRow_, r);
        }
        if (rel.y < -2.5f && phase_ == P_PLAY) { fwd_ = c.fwd; eliminated(c, "YOU FELL", c.head); c.sfx(SND_SPLAT, c.head, 1.0f); c.gore->splat(vec3(c.head.x, O.y - 12.5f, c.head.z), {0, 1, 0}, 2.0f); }
        if (rel.z < -14.5f && phase_ == P_PLAY) nextRound(c, true);
        if (roundT_ > 160.0f) { eliminated(c, "OUT OF TIME", c.head); }
    }
    void breakPanel(ModeCtx& c, int r, int s) {
        broken_[r][s] = true;
        dirty_ = true;
        const vec3 at = arenaOrigin(2) + panelPos(r, s);
        c.sfx(SND_GLASS, at, 1.0f);
        c.haptic(-1, 0.8f);
        shake_ = std::max(shake_, 0.4f);
    }
    void drawBridge(DecorBuilder& b, const vec3& O) const {
        for (int r = 0; r < kPairs; ++r) for (int s = 0; s < 2; ++s) {
            if (broken_[r][s]) continue;
            const vec3 p = O + panelPos(r, s);
            b.box(p + vec3(0, -0.1f, 0), {1.1f, 0.1f, 1.1f}, 0, DC_GLASS_TEAL);
            b.box(p + vec3(0, 0.0f, 0), {1.14f, 0.02f, 1.14f}, 0, DC_METAL_DK);
        }
        // broken frames glint at the bottom
        for (int r = 0; r < kPairs; ++r) for (int s = 0; s < 2; ++s) if (broken_[r][s]) {
            const vec3 p = O + panelPos(r, s);
            for (int k = 0; k < 5; ++k) b.box(p + vec3(std::cos(k * 1.3f) * 0.8f, 0.0f, std::sin(k * 1.3f) * 0.8f), {0.25f, 0.015f, 0.1f}, k * 0.9f, DC_GLASS_TEAL, true);
        }
    }

    // ---- 4: hide and seek ----
    void updHide(ModeCtx& c) {
        const vec3 O = arenaOrigin(3);
        const float dt = c.dt;
        const float dist = xzDist(warden_.pos, c.head);
        const vec3 toMe = flat(c.head - warden_.pos);
        const vec3 face(std::sin(warden_.yaw), 0, std::cos(warden_.yaw));
        const bool los = dist < 16 && canSee(c.world, warden_.pos + vec3(0, 2.0f, 0), c.head);
        const bool inCone = glm::dot(glm::normalize(toMe + vec3(0, 0.001f, 0)), face) > 0.35f;
        const bool hears = speed_ > 2.2f && dist < 4.0f + speed_ * 1.5f;
        float sp = 2.0f;
        if (los && (inCone || dist < 4.5f)) { warden_.state = 2; warden_.chase = 4.0f; warden_.target = c.head; c.sfx(SND_WHISTLE, warden_.pos, 1.0f); }
        else if (warden_.state == 2) { warden_.chase -= dt; if (warden_.chase <= 0) { warden_.state = 1; } }
        if (hears && warden_.state == 0) { warden_.state = 1; warden_.target = c.head; }
        if (warden_.state == 2) sp = 4.5f;
        else if (warden_.state == 1) sp = 3.0f;
        else if (xzDist(warden_.pos, warden_.target) < 1.0f) warden_.target = nav3_.at(rng_.i((int)nav3_.size()));
        // move along the nav graph
        BotApe w;
        w.nav.pos = warden_.pos;
        w.nav = warden_.walker;
        w.nav.pos = warden_.pos;
        const vec3 before = warden_.pos;
        w.nav.step(nav3_, c.world, warden_.target, sp, dt);
        warden_.walker = w.nav;
        warden_.pos = w.nav.pos;
        const vec3 mv = flat(warden_.pos - before);
        if (glm::length(mv) > 1e-4f) warden_.yaw = std::atan2(mv.x, mv.z);
        if (warden_.state == 1 && xzDist(warden_.pos, warden_.target) < 1.5f) warden_.state = 0;
        warden_.stride += glm::length(mv) * 0.4f;
        if (std::fmod(roundT_, 1.2f) < dt && sp > 2.5f) c.sfx(SND_THUD, warden_.pos, 0.7f, 0.7f);
        if (warden_.state == 2 && dist < 1.2f) { fwd_ = glm::normalize(flat(warden_.pos - c.head) + vec3(0, 0.001f, 0)); eliminated(c, "THE WARDEN FOUND YOU", warden_.pos); c.gore->blood(c.head, vec3(0, 0.3f, 0), 60, 4.0f, 0.8f); return; }
        // the bots: hide until found
        for (Bot& b : bots_) {
            if (b.dead) continue;
            b.ape.fig.useHands = false;
            b.ape.fig.lookAt = warden_.pos;
            if (xzDist(b.ape.nav.pos, warden_.pos) < 1.8f) {
                killBot(c, b, flatDir(warden_.pos, b.ape.nav.pos) * 6.0f + vec3(0, 3, 0), SND_BITE);
                warden_.state = 1; warden_.target = b.ape.nav.pos;
            }
            if (xzDist(b.ape.nav.pos, warden_.pos) < 9.0f && canSee(c.world, warden_.pos + vec3(0, 2, 0), b.ape.fig.pos) && b.speed > 0) {   // panicked: run away
                const vec3 away = b.ape.nav.pos + flatDir(warden_.pos, b.ape.nav.pos) * 5.0f;
                b.ape.walk(nav3_, c.world, nav3_.at(nav3_.nearest(away)), 4.2f, dt, 0);
            }
        }
        if (roundT_ > 55.0f) nextRound(c, true);
        (void)O;
    }
    void drawHide(DecorBuilder& b, const vec3& O, float time) const {
        drawMonster(b, M_WARDEN, warden_.pos, warden_.yaw, time, std::sin(time * 0.8f) * 0.4f, warden_.stride);
        if (warden_.state == 2) b.box(warden_.pos + vec3(0, 3.6f, 0), {0.07f, 0.07f, 0.07f}, 0, DC_RED, true);
        (void)O;
    }

    // ---- 5: the final fight ----
    void updFight(ModeCtx& c) {
        const vec3 O = arenaOrigin(4);
        const float dt = c.dt;
        hurtCd_ = std::max(0.0f, hurtCd_ - dt);
        for (float& s : swing_) s = std::max(0.0f, s - dt);
        EnemyEnv env;
        env.nav = nullptr;
        if (champ_.alive) {
            // the champion fights without the nav graph: straight at you, inside the ring
            champ_.hitFlash = std::max(0.0f, champ_.hitFlash - dt);
            champ_.stun = std::max(0.0f, champ_.stun - dt);
            if (champ_.stun <= 0) {
                vec3 d = flat(c.head - champ_.body.nav.pos);
                const float L = glm::length(d);
                if (L > 0.01f) d /= L;
                const float sp = L > 1.5f ? 3.4f : 0.0f;
                champ_.body.nav.pos += d * sp * dt;
                champ_.body.fig.yaw = std::atan2(d.x, d.z);
                float ph = champ_.body.phase;
                champ_.body.speed = glm::mix(champ_.body.speed, sp, 0.2f);
                champ_.body.fig.pos = champ_.body.nav.pos + vec3(0, 0.62f * champ_.body.fig.scale, 0);
                apeGait(champ_.body.fig, 0, champ_.body.speed, ph, dt);
                champ_.body.phase = ph;
                champ_.attack += L < 1.7f ? dt : -dt;
                champ_.attack = std::clamp(champ_.attack, 0.0f, 1.0f);
                if (champ_.attack > 0.8f && hurtCd_ <= 0) {   // a swing
                    champ_.attack = 0;
                    hurtCd_ = 1.0f;
                    hp_ -= 22;
                    hurt_ = 1.0f;
                    c.haptic(-1, 1.0f);
                    c.sfxUi(SND_HIT, 1.0f);
                    c.gore->blood(c.head + c.fwd * 0.4f, vec3(0, 0.2f, 0), 14, 3.0f, 0.5f);
                    champ_.body.fig.mouth = 1;
                    shake_ = 0.6f;
                    if (hp_ <= 0) { fwd_ = glm::normalize(flat(champ_.pos() - c.head) + vec3(0, 0.001f, 0)); eliminated(c, "THE CHAMPION BEAT YOU", champ_.pos()); return; }
                }
            }
            // your punches
            for (int h = 0; h < 2; ++h) {
                const HandIn& hd = c.hands[h];
                const float v = glm::length(hd.vel);
                if (v > 3.6f && swing_[h] <= 0 && glm::length(hd.pos - (champ_.pos() + vec3(0, 1.25f, 0))) < 0.85f) {
                    swing_[h] = 0.35f;
                    champ_.hp -= 12 + v * 2.5f;
                    champ_.hitFlash = 0.25f;
                    champ_.stun = 0.25f;
                    champ_.body.nav.pos += flatDir(c.head, champ_.pos()) * 0.6f;
                    c.sfx(SND_HIT, champ_.pos(), 1.0f);
                    c.gore->blood(champ_.pos() + vec3(0, 1.3f, 0), glm::normalize(hd.vel), 20, 4.0f, 0.5f);
                    c.haptic(h, 1.0f);
                    if (champ_.hp <= 0) {
                        champ_.alive = false;
                        champ_.body.fig.hasHead = true;
                        c.gore->burst(champ_.body.fig, glm::normalize(hd.vel) * 4.0f);
                        c.sfx(SND_SPLAT, champ_.pos(), 1.0f);
                        nextRound(c, true);
                        return;
                    }
                }
            }
        }
        // keep both inside the ring
        (void)O;
    }
    void drawFight(DecorBuilder& b, const vec3& O, float time) const {
        if (champ_.alive) {
            ApeFigure f = champ_.body.fig;
            f.flash = champ_.hitFlash * 4.0f;
            f.mouth = champ_.attack > 0.5f ? 1.0f : 0.0f;
            drawApe(b, f, O);
        }
        // the crowd on the rim
        for (int i = 0; i < 14; ++i) {
            const float a = i * 0.4488f;
            ApeFigure f;
            f.pos = O + vec3(std::cos(a) * 12.0f, 1.4f + std::max(0.0f, std::sin(time * 4.0f + i)) * 0.4f, std::sin(a) * 12.0f);
            f.yaw = std::atan2(-std::cos(a), -std::sin(a));
            f.look = botLook(i);
            f.mouth = 0.7f;
            f.useHands = false;
            drawApe(b, f, O);
        }
    }

    // state
    std::vector<Bot> bots_;
    int round_ = 0;
    bool won_all_ = false, dirty_ = true, red_ = false, noise_ = false, inBeam_ = false, navBuilt_[kRoundsTotal] = {};
    float roundT_ = 0, banner_ = 0, speed_ = 0, lightT_ = 0, graceT_ = 0, headTurn_ = 0, ropeAng_ = 0, hitT_ = 0, beamClear_ = 0, hp_ = 100, hurtCd_ = 0, flash_ = 0, swing_[2] = {0, 0};
    int ropeCount_ = 0, ropePrev_ = 0, ropeDir_ = 1, bridgeRow_ = 0, flashColor_ = DC_WHITE, spotted_ = 0;
    bool broken_[kPairs][2] = {};
    int fragile_[kPairs] = {};
    struct Warden { vec3 pos{0}, target{0}; float yaw = 0, chase = 0, stride = 0; int state = 0; NavWalker walker; } warden_;
    Enemy champ_;
    NavGraph nav3_;
    CollisionWorld cw_;
    vec3 prevHead_{0}, fwd_{0, 0, -1};
    std::string flashText_;
    Rng rng_{5};
};
}  // namespace

std::unique_ptr<Mode> makeGamesMode() { return std::make_unique<GamesMode>(); }

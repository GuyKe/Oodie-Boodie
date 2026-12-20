#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/enemy.h"
#include "ape/modes.h"

using glm::vec3;

// The Base: a derelict research facility. Loot it, mine ore in the caves, solve the fuse and keycard puzzles, and haul everything back to
// the recycler in the safe room before the shift ends. Things down here hunt by noise and by sight.
namespace {
constexpr float kShift = 540.0f;
constexpr int kQuota = 320;

class BaseMode : public Mode {
public:
    const char* name() const override { return "The Base"; }
    int zone() const override { return Z_BASE; }
    int door() const override { return D_BASE; }
    int musicId() const override { return MUS_BASE; }

    void buildMap() override {
        map_ = MapData();
        O_ = zoneOrigin(Z_BASE);
        Geo g(&map_.mesh);
        g.b.setTransform(glm::translate(glm::mat4(1.0f), O_));
        Rng rng(777);
        facility(g, rng);
        safeRoom(g);
        mines(g, rng);
        backrooms(g, rng);
        g.b.setTransform(glm::mat4(1.0f));
        for (MapLight& l : g.lights) l.pos += O_;
        map_.take(g);
        lo_ = O_ + vec3(-47, 0, -48);
        hi_ = O_ + vec3(51, 0, 21);
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        if (!built_) {
            built_ = true;
            cw_.setMesh(map_.colPos, map_.colIdx);
            // doors are closed during the nav build, so route finding stays inside what monsters can reach
            buildGridNav(nav_, cw_, lo_, hi_, 2.5f, 0.0f);
            nav_.autoLink(cw_, 3.6f, 0.22f, 0.7f);
        }
        rng_ = Rng(c.rng ? c.rng->next() : 3u);
        c.items->clear();
        c.gore->clear();
        c.items->setPackSlots(c.prog->packSlots());
        minesOpen_ = vaultOpen_ = false;
        fuses_[0] = fuses_[1] = false;
        glass_ = false;
        sold_ = 0;
        mined_ = 0;
        collDirty_ = true;
        for (OreNode& o : ore_) o.hp = 3;
        spawnLoot(c);
        spawnEnemies();
        c.teleport(O_ + vec3(0, 0, 4));
        banner_ = 5.0f;
        prevHead_ = c.head;
        noise_ = 0;
        padT_ = 0;
        for (int h = 0; h < 2; ++h) swing_[h] = 0;
    }

    bool takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& i) override {
        if (!collDirty_) return false;
        collDirty_ = false;
        DecorMesh scratch;
        DecorBuilder b(&scratch);
        if (!minesOpen_) b.colliderBox(O_ + vec3(8.5f, 1.6f, 0), {0.2f, 1.7f, 1.6f}, 0);
        if (!vaultOpen_) b.colliderBox(O_ + vec3(-35.0f, 1.6f, 13.8f), {1.6f, 1.7f, 0.2f}, 0);
        p = b.collisionPositions();
        i = b.collisionIndices();
        return true;
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) return;
        banner_ = std::max(0.0f, banner_ - c.dt);
        const float speed = glm::length(flat(c.head - prevHead_)) / std::max(c.dt, 1e-4f);
        prevHead_ = c.head;
        noise_ = std::max(0.0f, noise_ - c.dt * 5.0f);
        noise_ = std::max(noise_, speed > 2.8f ? 2.0f + speed * 1.4f : 0.0f);
        for (int h = 0; h < 2; ++h) {
            const float v = glm::length(c.hands[h].vel);
            if (v > 7.0f) noise_ = std::max(noise_, 9.0f);
        }
        puzzles(c);
        mining(c);
        recycler(c);
        EnemyEnv env;
        env.nav = &nav_;
        env.noise = noise_;
        env.look = c.fwd;
        for (Enemy& e : en_) {
            if (!e.alive) continue;
            // infected apes can be punched
            if (e.kind == E_INFECTED) for (int h = 0; h < 2; ++h) {
                const HandIn& hd = c.hands[h];
                if (!hd.gripping() && glm::length(hd.vel) > 4.2f && glm::length(hd.pos - (e.pos() + vec3(0, 1.1f, 0))) < 0.75f && swing_[h] <= 0) {
                    swing_[h] = 0.35f;
                    e.hurt(c, 22 + glm::length(hd.vel) * 3, glm::normalize(hd.vel));
                    c.haptic(h, 1.0f);
                }
            }
            if (e.update(c, env, rng_)) {
                fwd_ = glm::normalize(flat(e.pos() - c.head) + vec3(0, 0.001f, 0));
                killedBy_ = e.kind;
                report_.won = false;
                report_.title = "YOU DIDN'T MAKE IT";
                report_.xp = 10 + sold_ / 6;
                report_.scraps = sold_ / 2;
                report_.lines = {std::string("KILLED BY ") + (e.kind == E_INFECTED ? "AN INFECTED APE" : monsterName(e.kind)), "SOLD: " + std::to_string(sold_) + " SCRAPS", "LOST THE BACKPACK"};
                die(c, "monster", e.pos());
                c.sfxUi(e.kind == M_HOLLOW ? SND_SHRIEK : SND_ROAR, 1.0f);
                c.gore->blood(c.head + fwd_ * 0.5f, vec3(0, 0.3f, 0), 60, 4.0f, 0.8f);
                break;
            }
        }
        for (float& s : swing_) s = std::max(0.0f, s - c.dt);
        // leaving: the lift pad in the safe room
        const vec3 pad = O_ + vec3(6, 0, 6);
        if (xzDist(c.head, pad) < 1.3f) {
            padT_ += c.dt;
            if (padT_ > 2.5f) leave(c);
        } else padT_ = 0;
        if (kShift - t_ <= 0) leave(c);
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        for (const Enemy& e : en_) e.draw(b, time);
        // the doors
        if (!minesOpen_) {
            b.box(O_ + vec3(8.5f, 1.6f, 0), {0.15f, 1.6f, 1.55f}, 0, DC_HAZARD);
            b.box(O_ + vec3(8.3f, 1.6f, 0), {0.04f, 1.0f, 1.0f}, 0, DC_BLACK);
            b.textCentered("LOCKED", O_ + vec3(8.27f, 2.2f, 0), vec3(0, 0, 1), vec3(0, 1, 0), 0.03f, DC_RED, true);
            b.box(O_ + vec3(8.2f, 1.2f, 1.9f), {0.05f, 0.14f, 0.1f}, 0, DC_BLUE_LED(), true);   // card reader
        }
        if (!vaultOpen_) {
            b.box(O_ + vec3(-35.0f, 1.6f, 13.8f), {1.55f, 1.6f, 0.15f}, 0, DC_METAL);
            b.textCentered("VAULT", O_ + vec3(-35.0f, 2.8f, 13.6f), vec3(-1, 0, 0), vec3(0, 1, 0), 0.04f, DC_YELLOW, true);
        }
        for (int i = 0; i < 2; ++i) {
            const vec3 s = O_ + vec3(-40.0f + i * 1.0f, 1.3f, 21.5f);
            b.box(s, {0.14f, 0.2f, 0.06f}, 0, fuses_[i] ? DC_GREEN : DC_RED, true);
        }
        for (const OreNode& o : ore_) if (o.hp > 0) {
            const vec3 p = o.pos;
            b.sphereM(glm::translate(glm::mat4(1.0f), p) * glm::scale(glm::mat4(1.0f), vec3(0.32f, 0.26f, 0.3f)), DC_CONCRETE_DK, false, 4, 8);
            for (int k = 0; k < 3; ++k) b.gem(glm::translate(glm::mat4(1.0f), p + vec3(0.1f * (k - 1), 0.1f + 0.05f * k, 0.12f)) * glm::scale(glm::mat4(1.0f), vec3(0.7f, 1.3f, 0.7f)), 0.07f, k == 1 ? DC_DIAMOND : DC_GOLD, true);
        }
        if (!glass_) b.box(O_ + vec3(-28.5f, 1.15f, -13.6f), {0.5f, 0.45f, 0.03f}, 0, DC_GLASS_TEAL);
        // the recycler's mouth pulses
        b.box(O_ + vec3(0, 1.62f, -6.3f), {0.8f, 0.03f, 0.8f}, 0, DC_ORANGE, true);
        if (padT_ > 0) b.box(O_ + vec3(6, 0.04f, 6), {1.2f * std::min(1.0f, padT_ / 2.5f), 0.02f, 0.05f}, 0, DC_GREEN, true);
        if (phase_ == P_DYING && !won_) drawJumpscare(b, killedBy_ == E_INFECTED ? M_RIPPER : killedBy_, eye, fwd_, deathCamT());
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, "THE BASE", "LOOT. SELL. DON'T MAKE A SOUND.", DC_ORANGE, std::min(1.0f, banner_));
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "SHIFT COMPLETE", "", DC_GREEN, 1.0f);
        if (flash_ > 0) drawBanner(b, eye, fwd_, flashText_, "", DC_YELLOW, std::min(1.0f, flash_));
    }

    std::vector<std::string> hud(const vec3&) const override {
        char s[64];
        std::vector<std::string> l = {"THE BASE"};
        std::snprintf(s, sizeof s, "SOLD %d / %d", sold_, kQuota);
        l.push_back(s);
        const int left = (int)std::max(0.0f, kShift - t_);
        std::snprintf(s, sizeof s, "SHIFT %d:%02d", left / 60, left % 60);
        l.push_back(s);
        l.push_back(minesOpen_ ? "MINES: OPEN" : "MINES: LOCKED");
        l.push_back(vaultOpen_ ? "VAULT: OPEN" : "VAULT: SEALED");
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.72f;
        s.clear = glm::vec4(0.003f, 0.004f, 0.006f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override {
        for (Enemy& e : en_) if (e.alive && glm::length(e.pos() - o) < 20 && glm::dot(glm::normalize(e.pos() + vec3(0, 1, 0) - o), d) > 0.93f) e.stun = 4.0f;
    }

private:
    static int DC_BLUE_LED() { return DC_NEON_BLUE; }
    struct OreNode { vec3 pos; int hp; };

    void flash(const std::string& t) { flashText_ = t; flash_ = 2.0f; }

    // ---------- map ----------
    void facility(Geo& g, Rng& rng) {
        const float x0 = -48, x1 = -8.5f, z0 = -22, z1 = 22, H = 3.6f;
        g.floorSlab(x0, z0, x1, z1, 0, DC_TILE_DK);
        g.ceilingSlab(x0, z0, x1, z1, H, DC_CONCRETE_DK);
        g.wall({x0, 0, z0}, {x1, 0, z0}, H, 0.4f, DC_CONCRETE, {}, DC_METAL_DK);
        g.wall({x0, 0, z1}, {x1, 0, z1}, H, 0.4f, DC_CONCRETE, {}, DC_METAL_DK);
        g.wall({x0, 0, z0}, {x0, 0, z1}, H, 0.4f, DC_CONCRETE, {}, DC_METAL_DK);
        // the corridor walls with a doorway for every room
        for (int side = -1; side <= 1; side += 2) {
            std::vector<Geo::Gap> gaps;
            for (int col = 0; col < 3; ++col) { const float cx = -42 + col * 12.5f; gaps.push_back({(cx - 1.1f - x0) / (x1 - x0), (cx + 1.1f - x0) / (x1 - x0), 2.6f}); }
            g.wall({x0, 0, side * 1.7f}, {x1, 0, side * 1.7f}, H, 0.3f, DC_WALL_YEL, gaps, DC_METAL_DK);
        }
        for (float x : {-36.0f, -23.5f}) { g.wall({x, 0, z0}, {x, 0, -1.7f}, H, 0.3f, DC_CONCRETE, {}, DC_METAL_DK); g.wall({x, 0, 1.7f}, {x, 0, z1}, H, 0.3f, DC_CONCRETE, {}, DC_METAL_DK); }
        // corridor lights, hazard stripes, vents, pipes
        for (float x = -45; x < -9; x += 6) g.fluorescent({x, H - 0.3f, 0}, 1.8f, 0, 9.0f, 0.5f, 1, (std::fmod(x, 12.0f) == 0) ? 0.7f : 0.15f);
        g.hazardStripe({-47, 0, 1.2f}, {-9, 0, 1.2f}, 0.15f);
        for (int i = 0; i < 6; ++i) g.pipe({-47, H - 0.35f - (i % 2) * 0.2f, -1.4f}, {-9, H - 0.35f - (i % 2) * 0.2f, -1.4f}, 0.07f, DC_METAL_DK);
        g.vent({-30.0f, 3.2f, -1.6f}, 0, 1.0f, 0.5f);
        // rooms: three columns, two rows
        for (int row = 0; row < 2; ++row) for (int col = 0; col < 3; ++col) {
            const float cx = -42 + col * 12.5f, cz = row ? 12.0f : -12.0f, s = row ? 1.0f : -1.0f;
            const int kind = (row * 3 + col) % 4;
            g.lamp({cx, 2.8f, cz}, 9.0f, kind == 2 ? vec3(0.5f, 0.9f, 1.0f) : vec3(1.0f, 0.9f, 0.7f), 0.8f, 2, rng.chance(0.5f) ? 0.5f : 0.1f);
            g.deco({cx, H - 0.1f, cz}, {1.2f, 0.04f, 0.35f}, DC_WHITE, 0, true);
            if (kind == 0) { for (int k = 0; k < 3; ++k) g.desk({cx - 3.0f + k * 3.0f, 0, cz + s * 5.0f}, 0, 1.8f, 0.9f); for (int k = 0; k < 3; ++k) g.monitor({cx - 3.0f + k * 3.0f, 1.0f, cz + s * 5.0f}, s < 0 ? 3.14159f : 0, 0.5f, 0.35f, k == 0 ? DC_RED : DC_CYAN); }
            else if (kind == 1) { for (int k = 0; k < 4; ++k) g.shelf({cx - 4.0f + k * 2.6f, 0, cz}, 0, 2.2f, 2.8f, DC_METAL_DK, true); }
            else if (kind == 2) { for (int k = 0; k < 5; ++k) { g.solid({cx - 4.0f + k * 2.0f, 1.0f, cz + s * 6.0f}, {0.5f, 1.0f, 0.45f}, DC_METAL_DK, 0); g.deco({cx - 4.0f + k * 2.0f, 1.4f, cz + s * 5.54f}, {0.3f, 0.05f, 0.01f}, k % 2 ? DC_GREEN : DC_NEON_RED, 0, true); } }
            else { for (int k = 0; k < 5; ++k) g.locker({cx - 4.0f + k * 0.8f, 0, cz + s * 7.5f}, s < 0 ? 0.0f : 3.14159f, DC_NEON_BLUE, k == 2); g.crate({cx + 2.0f, 0, cz}, 1.0f, 0.3f); g.crate({cx + 3.2f, 0, cz + 0.8f}, 0.7f, 1.0f); }
            g.rubble({cx + rng.range(-3.0f, 3.0f), 0, cz + rng.range(-4.0f, 4.0f)}, 1.4f, 5, (uint32_t)(row * 3 + col + 3));
            for (int k = 0; k < 2; ++k) lootSpots_.push_back({O_ + vec3(cx + rng.range(-4.0f, 4.0f), 0.1f, cz + rng.range(-5.0f, 5.0f)), 0});
            if (kind == 0 || kind == 3) crawlerSpots_.push_back(O_ + vec3(cx, 0, cz + s * 3.0f));
        }
        // blood on the floor and a message on the wall
        for (int i = 0; i < 8; ++i) g.deco({rng.range(-46.0f, -10.0f), 0.007f, rng.range(-1.0f, 1.0f)}, {rng.range(0.3f, 1.2f), 0.004f, rng.range(0.3f, 0.7f)}, DC_BLOOD, rng.range(0, 6.28f));
        g.b.textCentered("DON'T GO IN THE VENTS", {-20.0f, 2.3f, -1.5f}, {1, 0, 0}, {0, 1, 0}, 0.04f, DC_BLOOD_BRIGHT, false);
        // the vault behind the north-west room: a sealed door and a back room
        g.wall({-38.5f, 0, 14.0f}, {-31.5f, 0, 14.0f}, H, 0.3f, DC_METAL_DK, {{0.28f, 0.72f, 3.3f}}, DC_HAZARD);
        for (int k = 0; k < 6; ++k) g.shelf({-37.0f + k * 1.2f, 0, 20.4f}, 0, 1.0f, 1.6f, DC_METAL, false);
        vaultSpots_ = {O_ + vec3(-37, 1.0f, 20.3f), O_ + vec3(-35, 1.0f, 20.3f), O_ + vec3(-33, 1.0f, 20.3f), O_ + vec3(-36, 0.1f, 17.0f), O_ + vec3(-34, 0.1f, 17.0f)};
        g.lamp({-35.0f, 3.0f, 18.0f}, 7.0f, {1.0f, 0.85f, 0.4f}, 1.0f, 5);
        // fuse panel on the far wall: two sockets
        g.solid({-39.6f, 1.3f, 21.7f}, {1.2f, 0.9f, 0.12f}, DC_METAL_DK, 0);
        g.b.textCentered("POWER", {-39.5f, 2.0f, 21.5f}, {-1, 0, 0}, {0, 1, 0}, 0.025f, DC_ORANGE, true);
        // the case with the keycard
        g.solid({-28.5f, 0.45f, -13.6f}, {0.5f, 0.45f, 0.4f}, DC_METAL, 0);
        g.lamp({-28.5f, 2.0f, -13.0f}, 4.0f, {0.4f, 0.8f, 1.0f}, 0.8f);
    }

    void safeRoom(Geo& g) {
        const float H = 4.5f;
        g.floorSlab(-8.5f, -8, 8.5f, 8, 0, DC_TILE);
        g.ceilingSlab(-8.5f, -8, 8.5f, 8, H, DC_CONCRETE);
        g.wall({-8.5f, 0, -8}, {-8.5f, 0, 8}, H, 0.3f, DC_WALL_YEL, {{0.38f, 0.62f, 3.0f}}, DC_METAL_DK);
        g.wall({8.5f, 0, -8}, {8.5f, 0, 8}, H, 0.3f, DC_WALL_YEL, {{0.38f, 0.62f, 3.3f}}, DC_METAL_DK);
        g.wall({-8.5f, 0, 8}, {8.5f, 0, 8}, H, 0.3f, DC_WALL_YEL, {}, DC_METAL_DK);
        g.wall({-8.5f, 0, -8}, {8.5f, 0, -8}, H, 0.3f, DC_WALL_YEL, {{0.4f, 0.6f, 3.2f}}, DC_METAL_DK);
        for (int i = 0; i < 4; ++i) g.fluorescent({-5.0f + i * 3.3f, H - 0.2f, 0}, 2.0f, 0, 9.0f, 0.75f, 9);
        // the recycler: a hopper with a glowing throat
        g.solid({0, 0.9f, -6.6f}, {1.3f, 0.9f, 1.0f}, DC_METAL_DK, 0);
        g.solid({0, 1.9f, -7.2f}, {1.3f, 0.5f, 0.35f}, DC_METAL, 0);
        g.deco({0, 1.8f, -6.0f}, {1.0f, 0.03f, 0.6f}, DC_BLACK, 0);
        g.b.textCentered("RECYCLER", {0, 3.3f, -7.7f}, {1, 0, 0}, {0, 1, 0}, 0.05f, DC_ORANGE, true);
        g.b.textCentered("THROW LOOT IN", {0, 2.9f, -7.7f}, {1, 0, 0}, {0, 1, 0}, 0.02f, DC_WHITE, true);
        g.lamp({0, 3.2f, -5.5f}, 8.0f, {1.0f, 0.6f, 0.25f}, 1.1f);
        // lift pad
        g.solid({6, 0.04f, 6}, {1.3f, 0.04f, 1.3f}, DC_METAL, 0);
        g.deco({6, 0.09f, 6}, {1.1f, 0.01f, 1.1f}, DC_GREEN, 0, true);
        g.b.textCentered("LEAVE", {6, 2.4f, 7.7f}, {-1, 0, 0}, {0, 1, 0}, 0.04f, DC_GREEN, true);
        g.lamp({6, 3.0f, 6}, 6.0f, {0.4f, 1.0f, 0.5f}, 0.8f);
        // a rack with the pickaxe, lockers, a couch
        g.solid({-4.0f, 0.5f, 7.3f}, {1.4f, 0.5f, 0.35f}, DC_BRICK, 0);
        for (int i = 0; i < 4; ++i) g.locker({-8.0f, 0, -3.0f + i * 0.8f}, 1.5708f, DC_NEON_BLUE);
        g.sign({3.5f, 2.4f, 7.7f}, {-1, 0, 0}, "QUOTA 320", 0.04f, DC_BLACK, DC_YELLOW, true);
        g.deco({3.5f, 1.2f, 7.85f}, {0.5f, 0.6f, 0.02f}, DC_METAL_DK, 0);
    }

    void mines(Geo& g, Rng& rng) {
        const float x0 = 8.5f, x1 = 52, z0 = -20, z1 = 20, H = 5.0f;
        g.floorSlab(x0, z0, x1, z1, 0, DC_DIRT);
        g.ceilingSlab(x0, z0, x1, z1, H, DC_CONCRETE_DK);
        g.wall({x0, 0, z0}, {x1, 0, z0}, H, 0.5f, DC_DIRT);
        g.wall({x0, 0, z1}, {x1, 0, z1}, H, 0.5f, DC_DIRT);
        g.wall({x1, 0, z0}, {x1, 0, z1}, H, 0.5f, DC_DIRT);
        // boulders and support beams make the cave twisty
        for (int i = 0; i < 18; ++i) {
            const float x = rng.range(14.0f, 48.0f), z = rng.range(-17.0f, 17.0f);
            if (std::fabs(z) < 1.5f && x < 16) continue;
            g.solid({x, 1.2f, z}, {rng.range(0.8f, 2.4f), rng.range(1.0f, 2.2f), rng.range(0.8f, 2.4f)}, rng.chance(0.5f) ? DC_DIRT : DC_CONCRETE_DK, rng.range(0, 3.14f));
        }
        for (float x = 14; x < 50; x += 7) for (float z : {-8.0f, 8.0f}) { g.pillar({x, 0, z}, H, 0.22f, DC_WOOD_DARK, DC_WOOD); g.deco({x, H - 0.3f, z}, {0.2f, 0.12f, 3.0f}, DC_WOOD, 0); }
        for (float x = 14; x < 50; x += 11) g.lamp({x, 3.5f, rng.range(-6.0f, 6.0f)}, 10.0f, {1.0f, 0.6f, 0.3f}, 0.9f, 6, 0.4f);
        // ore veins on the walls
        for (int i = 0; i < 12; ++i) {
            const float z = (i % 2 ? z1 : z0) + (i % 2 ? -0.9f : 0.9f);
            ore_.push_back({O_ + vec3(rng.range(14.0f, 50.0f), rng.range(0.8f, 1.8f), z), 3});
        }
        ore_.push_back({O_ + vec3(51.0f, 1.0f, -6), 3}); ore_.push_back({O_ + vec3(51.0f, 1.4f, 6), 3});
        g.rubble({30, 0, 0}, 3.0f, 12, 31, DC_DIRT);
        g.b.textCentered("HOLD THE LINE", {9.0f, 3.0f, -10.0f}, {1, 0, 0}, {0, 1, 0}, 0.04f, DC_BLOOD_BRIGHT, false);
        for (int i = 0; i < 4; ++i) lootSpots_.push_back({O_ + vec3(rng.range(16.0f, 50.0f), 0.1f, rng.range(-16.0f, 16.0f)), 1});
        infectedSpots_ = {O_ + vec3(25, 0, -10), O_ + vec3(38, 0, 9), O_ + vec3(46, 0, -3)};
    }

    void backrooms(Geo& g, Rng& rng) {
        const float x0 = -30, x1 = 30, z0 = -48, z1 = -8, H = 3.0f;
        g.floorSlab(x0, z0, x1, z1, 0, DC_CARPET);
        g.ceilingSlab(x0, z0, x1, z1, H, DC_WALL_YEL);
        g.wall({x0, 0, z0}, {x1, 0, z0}, H, 0.3f, DC_WALL_YEL);
        g.wall({x0, 0, z0}, {x0, 0, z1}, H, 0.3f, DC_WALL_YEL);
        g.wall({x1, 0, z0}, {x1, 0, z1}, H, 0.3f, DC_WALL_YEL);
        g.wall({x0, 0, z1}, {-1.6f, 0, z1}, H, 0.3f, DC_WALL_YEL);
        g.wall({1.6f, 0, z1}, {x1, 0, z1}, H, 0.3f, DC_WALL_YEL);
        // rows of walls, each with a gap near one end and a couple of random doorways
        int row = 0;
        for (float z = -12; z > -46; z -= 4.0f, ++row) {
            const float W = x1 - x0;
            std::vector<Geo::Gap> gaps;
            const float end = (row % 2) ? 0.04f : 0.96f;
            gaps.push_back({std::max(0.0f, end - 0.06f), std::min(1.0f, end + 0.06f), 2.4f});
            for (int k = 0; k < 2; ++k) { const float t = rng.range(0.15f, 0.85f); gaps.push_back({t - 2.0f / W, t + 2.0f / W, 2.4f}); }
            std::sort(gaps.begin(), gaps.end(), [](const Geo::Gap& a, const Geo::Gap& b) { return a.t0 < b.t0; });
            // merge overlapping gaps
            std::vector<Geo::Gap> m;
            for (const Geo::Gap& gp : gaps) { if (!m.empty() && gp.t0 <= m.back().t1) m.back().t1 = std::max(m.back().t1, gp.t1); else m.push_back(gp); }
            g.wall({x0, 0, z}, {x1, 0, z}, H, 0.25f, DC_WALL_YEL, m);
            for (float x = x0 + 5; x < x1; x += 10) g.fluorescent({x + rng.range(-1.0f, 1.0f), H - 0.1f, z + 2.0f}, 1.6f, 0, 8.0f, 0.55f, 8, rng.chance(0.4f) ? 0.9f : 0.1f);
            if (rng.chance(0.5f)) lootSpots_.push_back({O_ + vec3(rng.range(x0 + 2, x1 - 2), 0.1f, z + 2.0f), 2});
            if (rng.chance(0.5f)) lootSpots_.push_back({O_ + vec3(rng.range(x0 + 2, x1 - 2), 0.1f, z + 2.0f), 2});
        }
        g.b.textCentered("IT HUMS", {0, 1.9f, -47.6f}, {1, 0, 0}, {0, 1, 0}, 0.05f, DC_BLOOD, false);
        stillSpots_ = {O_ + vec3(-20, 0, -42), O_ + vec3(18, 0, -30)};
    }

    // ---------- run ----------
    void spawnLoot(ModeCtx& c) {
        ItemSystem& it = *c.items;
        it.spawn(I_PICKAXE, O_ + vec3(-4.0f, 1.2f, 7.1f));
        it.spawn(I_BOTTLE, O_ + vec3(-2.0f, 0.9f, 7.1f));
        for (const Loot& l : lootSpots_) {
            int kind;
            const float r = rng_.f();
            if (l.sector == 0) kind = r < 0.4f ? I_BOLT : r < 0.7f ? I_SCRAP : r < 0.85f ? I_BATTERY : I_BOTTLE;
            else if (l.sector == 1) kind = r < 0.5f ? I_ORE : r < 0.8f ? I_GOLD : I_SCRAP;
            else kind = r < 0.35f ? I_GOLD : r < 0.55f ? I_DIAMOND : r < 0.8f ? I_BOLT : I_SCRAP;
            it.spawn(kind, l.pos + vec3(0, 0.15f, 0));
        }
        // the puzzle pieces are always findable: fuses in two labs, the card behind glass
        it.spawn(I_FUSE, lootSpots_[1].pos + vec3(0, 0.2f, 0));
        it.spawn(I_FUSE, lootSpots_[8].pos + vec3(0, 0.2f, 0));
        it.spawn(I_KEY_BLUE, O_ + vec3(-28.5f, 1.0f, -13.9f));
        for (size_t i = 0; i < vaultSpots_.size(); ++i) it.spawn(i % 2 ? I_DIAMOND : I_GOLD, vaultSpots_[i]);
    }
    void spawnEnemies() {
        en_.clear();
        Enemy h1, h2;
        h1.place(M_HOLLOW, O_ + vec3(-30, 0, 0), 0);
        h2.place(M_HOLLOW, O_ + vec3(-14, 0, 14), 0);
        en_.push_back(h1);
        en_.push_back(h2);
        for (size_t i = 0; i < crawlerSpots_.size() && i < 3; ++i) { Enemy e; e.place(M_CRAWLER, crawlerSpots_[i], 0); e.body.nav.pos.y = 2.6f; en_.push_back(e); }
        for (const vec3& p : stillSpots_) { Enemy e; e.place(M_STILLBORN, p, 0); en_.push_back(e); }
        for (const vec3& p : infectedSpots_) { Enemy e; e.place(E_INFECTED, p, 0); en_.push_back(e); }
    }

    void puzzles(ModeCtx& c) {
        // fuses: hold one against a socket
        for (int i = 0; i < 2; ++i) {
            if (fuses_[i]) continue;
            const vec3 s = O_ + vec3(-40.0f + i * 1.0f, 1.3f, 21.4f);
            if (c.items->consumeNear(I_FUSE, s, 0.4f)) {
                fuses_[i] = true;
                c.sfx(SND_FUSE, s, 1.0f);
                c.haptic(-1, 0.6f);
                flash(i == 0 ? "FUSE 1 / 2" : "FUSE 2 / 2");
                if (fuses_[0] && fuses_[1]) { vaultOpen_ = true; collDirty_ = true; c.sfx(SND_DOOR, O_ + vec3(-35, 1, 14), 1.0f); noise_ = 22; flash("THE VAULT IS OPEN"); }
            }
        }
        // the keycard against the reader of the mines door
        if (!minesOpen_ && c.items->consumeNear(I_KEY_BLUE, O_ + vec3(8.2f, 1.2f, 1.9f), 0.45f)) {
            minesOpen_ = true;
            collDirty_ = true;
            c.sfx(SND_DOOR, O_ + vec3(8.5f, 1, 0), 1.0f);
            c.sfx(SND_BEEP, O_ + vec3(8.2f, 1.2f, 1.9f), 1.0f);
            flash("MINES UNLOCKED");
        }
        // smash the glass
        if (!glass_) for (int h = 0; h < 2; ++h) {
            const vec3 gp = O_ + vec3(-28.5f, 1.15f, -13.6f);
            if (glm::length(c.hands[h].pos - gp) < 0.55f && glm::length(c.hands[h].vel) > 2.8f) {
                glass_ = true;
                c.sfx(SND_GLASS, gp, 1.0f);
                c.haptic(h, 1.0f);
                noise_ = std::max(noise_, 16.0f);
                c.gore->blood(gp, vec3(0, 0, 1), 6, 2.5f, 0.6f);
            }
        }
    }

    void mining(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            const Item* held = c.items->held(h);
            if (!held || held->kind != I_PICKAXE) continue;
            const vec3 head = held->pos + held->rot * vec3(0, 0.0f, -0.45f);
            const float sp = glm::length(c.hands[h].vel);
            for (OreNode& o : ore_) {
                if (o.hp <= 0 || glm::length(head - o.pos) > 0.7f || sp < 2.8f || swing_[h] > 0) continue;
                swing_[h] = 0.45f;
                --o.hp;
                c.sfx(SND_PICK, o.pos, 1.0f);
                c.haptic(h, 0.9f);
                noise_ = std::max(noise_, 10.0f);
                c.gore->blood(o.pos, vec3(0, 1, 0), 0, 0, 0);
                if (o.hp <= 0) {
                    c.sfx(SND_ORE, o.pos, 1.0f);
                    for (int k = 0; k < 2; ++k) c.items->spawn(k == 1 && rng_.chance(0.35f) ? I_DIAMOND : I_ORE, o.pos + vec3(0, 0.1f, 0.1f * k), vec3(rng_.range(-1.0f, 1.0f), 2.0f, rng_.range(-1.0f, 1.0f)));
                    ++mined_;
                    c.prog->quest(Q_MINE_ORE);
                    c.prog->stat(Progress::S_ORE);
                }
            }
        }
    }

    void recycler(ModeCtx& c) {
        bool took = false;
        const int v = c.items->collectInside(O_ + vec3(0, 1.55f, -6.2f), 0.85f, &took);
        if (took) {
            sold_ += v;
            c.sfx(SND_COIN, O_ + vec3(0, 1.5f, -6.2f), 1.0f);
            c.sfx(SND_CLANG, O_ + vec3(0, 1.5f, -6.2f), 0.6f);
            c.prog->quest(Q_SELL_LOOT, v);
            c.prog->stat(Progress::S_SOLD, v);
            c.haptic(-1, 0.3f);
            flash("+" + std::to_string(v) + " SCRAPS");
        }
        flash_ = std::max(0.0f, flash_ - c.dt);
    }

    void leave(ModeCtx& c) {
        const bool win = sold_ >= kQuota;
        report_.won = win;
        report_.title = win ? "QUOTA MET" : "SHIFT OVER";
        report_.xp = sold_ / 3 + (win ? 80 : 20);
        report_.scraps = sold_;
        report_.research = win ? 8 : (sold_ > 100 ? 3 : 0);
        char s[64];
        std::snprintf(s, sizeof s, "SOLD: %d / %d SCRAPS", sold_, kQuota);
        report_.lines = {s, "ORE MINED: " + std::to_string(mined_)};
        finish(c, win);
    }

    struct Loot { vec3 pos; int sector; };
    vec3 O_{0}, lo_{0}, hi_{0};
    std::vector<Loot> lootSpots_;
    std::vector<vec3> vaultSpots_, crawlerSpots_, stillSpots_, infectedSpots_;
    std::vector<OreNode> ore_;
    std::vector<Enemy> en_;
    NavGraph nav_;
    CollisionWorld cw_;
    bool built_ = false, minesOpen_ = false, vaultOpen_ = false, glass_ = false, collDirty_ = true;
    bool fuses_[2] = {false, false};
    int sold_ = 0, mined_ = 0, killedBy_ = 0;
    float noise_ = 0, banner_ = 0, flash_ = 0, padT_ = 0, swing_[2] = {0, 0};
    std::string flashText_;
    vec3 prevHead_{0}, fwd_{0, 0, -1};
    Rng rng_{3};
};
}  // namespace

std::unique_ptr<Mode> makeBaseMode() { return std::make_unique<BaseMode>(); }

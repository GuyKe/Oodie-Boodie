#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/enemy.h"
#include "ape/modes.h"

using glm::vec3;

// The Backrooms: endless humming yellow corridors. Three levels, each a different maze; find the glowing exit door before what hums
// finds you.
namespace {
constexpr int kLevels = 3, kCells = 14;
constexpr float kCell = 4.5f, kH = 3.0f;

vec3 levelOrigin(int l) { return zoneOrigin(Z_BACKROOMS) + vec3(l * 90.0f, 0, 0); }
vec3 cellCenter(int l, int cx, int cz) { return levelOrigin(l) + vec3((cx + 0.5f) * kCell, 0, (cz + 0.5f) * kCell); }

class BackroomsMode : public Mode {
public:
    const char* name() const override { return "The Backrooms"; }
    int zone() const override { return Z_BACKROOMS; }
    int door() const override { return D_BACKROOMS; }
    int musicId() const override { return MUS_BACKROOMS; }

    void buildMap() override {
        map_ = MapData();
        Geo g(&map_.mesh);
        for (int l = 0; l < kLevels; ++l) buildLevel(g, l);
        g.b.setTransform(glm::mat4(1.0f));
        map_.take(g);
        // one nav graph for the three levels: a node per open cell
        for (int l = 0; l < kLevels; ++l) {
            base_[l] = (int)nav_.size();
            for (int z = 0; z < kCells; ++z) for (int x = 0; x < kCells; ++x) nav_.add(cellCenter(l, x, z));
            for (int z = 0; z < kCells; ++z) for (int x = 0; x < kCells; ++x) {
                if (x + 1 < kCells && !wallE_[l][z][x]) nav_.link(base_[l] + z * kCells + x, base_[l] + z * kCells + x + 1);
                if (z + 1 < kCells && !wallS_[l][z][x]) nav_.link(base_[l] + z * kCells + x, base_[l] + (z + 1) * kCells + x);
            }
        }
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        rng_ = Rng(c.rng ? c.rng->next() : 8u);
        level_ = 0;
        c.items->clear();
        c.gore->clear();
        enter(c);
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) return;
        const float dt = c.dt;
        banner_ = std::max(0.0f, banner_ - dt);
        fwd_ = c.fwd;
        const float speed = glm::length(flat(c.head - prevHead_)) / std::max(dt, 1e-4f);
        prevHead_ = c.head;
        noise_ = std::max(0.0f, noise_ - dt * 5.0f);
        noise_ = std::max(noise_, speed > 2.8f ? 2.0f + speed * 1.5f : 0.0f);
        EnemyEnv env;
        env.nav = &nav_;
        env.noise = noise_;
        env.look = c.fwd;
        for (Enemy& e : en_) {
            if (e.update(c, env, rng_)) {
                fwd_ = glm::normalize(flat(e.pos() - c.head) + vec3(0, 0.001f, 0));
                killer_ = e.kind;
                report_.won = false;
                report_.title = "LOST IN THE BACKROOMS";
                report_.xp = 10 + level_ * 40;
                report_.scraps = level_ * 20;
                report_.lines = {"LEVEL " + std::to_string(level_ + 1) + " / " + std::to_string(kLevels), std::string("TAKEN BY ") + monsterName(e.kind)};
                die(c, "monster", e.pos());
                c.sfxUi(SND_SHRIEK, 1.0f);
                break;
            }
        }
        // the hum gets louder near what hunts you
        float nearest = 99;
        for (const Enemy& e : en_) nearest = std::min(nearest, xzDist(e.pos(), c.head));
        if (nearest < 10 && std::fmod(t_, 1.4f) < dt) c.sfxUi(SND_HEARTBEAT, 0.9f);
        // the exit
        if (xzDist(c.head, exit_) < 1.6f && phase_ == P_PLAY) {
            c.prog->quest(Q_BACKROOMS_LEVELS);
            c.prog->stat(Progress::S_BACKROOMS);
            report_.xp += 50 + level_ * 25;
            report_.scraps += 30 + level_ * 15;
            c.sfxUi(SND_DOOR, 0.9f);
            ++level_;
            if (level_ >= kLevels) {
                report_.won = true;
                report_.title = "YOU WOKE UP";
                report_.xp += 100;
                report_.research = 8;
                report_.lines = {"ALL THREE LEVELS ESCAPED", "THE HUM STOPPED"};
                level_ = kLevels - 1;
                finish(c, true);
                return;
            }
            enter(c);
        }
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        for (const Enemy& e : en_) e.draw(b, time);
        // the exit door pulses
        const float g = 0.6f + 0.4f * std::sin(time * 3.0f);
        b.box(exit_ + vec3(0, 1.1f, 0), {0.9f * g + 0.1f, 1.1f, 0.05f}, 0, DC_GREEN, true);
        b.textCentered("EXIT", exit_ + vec3(0, 2.5f, 0.1f), vec3(1, 0, 0), vec3(0, 1, 0), 0.05f, DC_GREEN, true);
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, std::string("LEVEL ") + std::to_string(level_ + 1), "FIND THE EXIT. DON'T RUN.", DC_YELLOW, std::min(1.0f, banner_));
        if (phase_ == P_DYING && !won_) drawJumpscare(b, killer_ == E_INFECTED ? M_HOLLOW : killer_, eye, fwd_, deathCamT());
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "YOU ESCAPED", "", DC_GREEN, 1.0f);
    }

    std::vector<std::string> hud(const vec3& head) const override {
        char s[64];
        std::vector<std::string> l = {"THE BACKROOMS"};
        std::snprintf(s, sizeof s, "LEVEL %d / %d", level_ + 1, kLevels);
        l.push_back(s);
        std::snprintf(s, sizeof s, "EXIT %dM", (int)xzDist(head, exit_));
        l.push_back(s);
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.5f;
        s.clear = glm::vec4(0.06f, 0.055f, 0.02f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    std::vector<vec3> debugActors() const override { std::vector<vec3> v; for (const Enemy& e : en_) if (e.alive) v.push_back(e.pos()); return v; }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override {
        for (Enemy& e : en_) if (glm::dot(glm::normalize(e.pos() + vec3(0, 1, 0) - o), d) > 0.93f) e.stun = 4.0f;
    }

private:
    void buildLevel(Geo& g, int l) {
        Rng rng(1000 + l * 77);
        const vec3 O = levelOrigin(l);
        g.b.setTransform(glm::translate(glm::mat4(1.0f), O));
        const float S = kCell * kCells;
        g.floorSlab(0, 0, S, S, 0, DC_CARPET);
        g.ceilingSlab(0, 0, S, S, kH, DC_WALL_YEL);
        g.wall({0, 0, 0}, {S, 0, 0}, kH, 0.3f, DC_WALL_YEL, {}, DC_WOOD_DARK);
        g.wall({0, 0, S}, {S, 0, S}, kH, 0.3f, DC_WALL_YEL, {}, DC_WOOD_DARK);
        g.wall({0, 0, 0}, {0, 0, S}, kH, 0.3f, DC_WALL_YEL, {}, DC_WOOD_DARK);
        g.wall({S, 0, 0}, {S, 0, S}, kH, 0.3f, DC_WALL_YEL, {}, DC_WOOD_DARK);
        // maze by depth-first carving
        std::vector<int> seen(kCells * kCells, 0);
        for (int z = 0; z < kCells; ++z) for (int x = 0; x < kCells; ++x) { wallE_[l][z][x] = true; wallS_[l][z][x] = true; }
        std::vector<int> st{0};
        seen[0] = 1;
        while (!st.empty()) {
            const int cur = st.back(), cx = cur % kCells, cz = cur / kCells;
            int opts[4], n = 0;
            if (cx + 1 < kCells && !seen[cur + 1]) opts[n++] = 0;
            if (cx > 0 && !seen[cur - 1]) opts[n++] = 1;
            if (cz + 1 < kCells && !seen[cur + kCells]) opts[n++] = 2;
            if (cz > 0 && !seen[cur - kCells]) opts[n++] = 3;
            if (!n) { st.pop_back(); continue; }
            const int o = opts[rng.i(n)];
            int nx = cx, nz = cz;
            if (o == 0) { wallE_[l][cz][cx] = false; nx++; }
            else if (o == 1) { wallE_[l][cz][cx - 1] = false; nx--; }
            else if (o == 2) { wallS_[l][cz][cx] = false; nz++; }
            else { wallS_[l][cz - 1][cx] = false; nz--; }
            seen[nz * kCells + nx] = 1;
            st.push_back(nz * kCells + nx);
        }
        // knock out some extra walls so there are loops
        for (int i = 0; i < kCells * 3; ++i) { const int x = rng.i(kCells - 1), z = rng.i(kCells - 1); if (rng.chance(0.5f)) wallE_[l][z][x] = false; else wallS_[l][z][x] = false; }
        for (int z = 0; z < kCells; ++z) for (int x = 0; x < kCells; ++x) {
            if (x + 1 < kCells && wallE_[l][z][x]) g.solid({(x + 1) * kCell, kH * 0.5f, (z + 0.5f) * kCell}, {0.15f, kH * 0.5f, kCell * 0.5f + 0.15f}, DC_WALL_YEL, 0);
            if (z + 1 < kCells && wallS_[l][z][x]) g.solid({(x + 0.5f) * kCell, kH * 0.5f, (z + 1) * kCell}, {kCell * 0.5f + 0.15f, kH * 0.5f, 0.15f}, DC_WALL_YEL, 0);
            // lights: a panel in every other cell, some failing
            if ((x + z) % 2 == 0) g.fluorescent({(x + 0.5f) * kCell, kH - 0.05f, (z + 0.5f) * kCell}, 1.6f, rng.chance(0.5f) ? 0 : 1.5708f, 7.5f, 0.5f, l, rng.chance(0.25f + 0.1f * l) ? 0.85f : 0.05f);
            if (rng.chance(0.05f)) g.deco({(x + 0.5f) * kCell + rng.range(-1.0f, 1.0f), 0.008f, (z + 0.5f) * kCell + rng.range(-1.0f, 1.0f)}, {0.6f, 0.004f, 0.4f}, DC_BROWN, rng.range(0, 3.0f));
        }
        // the exit: far corner cell; the start: near corner
        exit_c_[l] = {kCells - 1, kCells - 1};
        for (MapLight& li : g.lights) li.pos += O;
    }

    void enter(ModeCtx& c) {
        en_.clear();
        const vec3 start = cellCenter(level_, 0, 0);
        exit_ = cellCenter(level_, kCells - 1, kCells - 1) + vec3(kCell * 0.35f, 0, 0);
        c.teleport(start);
        prevHead_ = start;
        banner_ = 4.0f;
        // what lives here
        auto at = [&](int k, int cx, int cz) { Enemy e; e.place(k, cellCenter(level_, cx, cz), 0); en_.push_back(e); };
        at(M_HOLLOW, kCells / 2, kCells / 2);
        at(M_STILLBORN, kCells - 3, 3);
        if (level_ >= 1) at(M_LINGERER, 3, kCells - 3);
        if (level_ >= 2) { at(M_HOLLOW, kCells - 4, kCells - 4); at(M_STILLBORN, 6, 2); }
        for (int i = 0; i < 3; ++i) c.items->spawn(I_BOTTLE, cellCenter(level_, 2 + rng_.i(kCells - 4), 2 + rng_.i(kCells - 4)) + vec3(0, 0.3f, 0));
        for (const Enemy& e : en_) (void)e;
    }

    NavGraph nav_;
    int base_[kLevels] = {};
    bool wallE_[kLevels][kCells][kCells] = {};
    bool wallS_[kLevels][kCells][kCells] = {};
    struct XY { int x, z; } exit_c_[kLevels] = {};
    std::vector<Enemy> en_;
    vec3 exit_{0}, prevHead_{0}, fwd_{0, 0, -1};
    int level_ = 0, killer_ = 0;
    float banner_ = 0, noise_ = 0;
    Rng rng_{8};
};
}  // namespace

std::unique_ptr<Mode> makeBackroomsMode() { return std::make_unique<BackroomsMode>(); }

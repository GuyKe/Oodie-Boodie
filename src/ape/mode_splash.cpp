#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/monsters.h"

using glm::vec3;

// Don't Splash: seven rounds across a flooded hall on platforms that sink once you stand on them, with the Mako swimming under you.
// It gets faster every round. Three AI apes cross with you.
namespace {
constexpr int kCols = 3, kRows = 9, kRounds = 7;
constexpr float kWaterY = -1.25f;

class SplashMode : public Mode {
public:
    const char* name() const override { return "Don't Splash"; }
    int zone() const override { return Z_SPLASH; }
    int door() const override { return D_SPLASH; }
    int musicId() const override { return MUS_HUNT; }

    void buildMap() override {
        map_ = MapData();
        O_ = zoneOrigin(Z_SPLASH);
        Geo g(&map_.mesh);
        g.b.setTransform(glm::translate(glm::mat4(1.0f), O_));
        const float X = 13, Z0 = -30, Z1 = 30, H = 12;
        // the basin
        g.solid({0, -4.0f, 0}, {X + 1, 1.0f, 31}, DC_CONCRETE_DK, 0);
        g.solid({0, kWaterY - 0.25f, 0}, {X, 0.25f, 29.5f}, DC_WATER_DK, 0);
        g.deco({0, kWaterY + 0.002f, 0}, {X - 0.2f, 0.004f, 29.3f}, DC_WATER, 0, false);
        // decks
        g.solid({0, -0.5f, 23.0f}, {X, 0.5f, 7.0f}, DC_METAL, 0);
        g.solid({0, -0.5f, -24.0f}, {X, 0.5f, 6.0f}, DC_METAL, 0);
        g.hazardStripe({-X + 1, 0.0f, 17.5f}, {X - 1, 0.0f, 17.5f}, 0.3f);
        g.hazardStripe({-X + 1, 0.0f, -18.5f}, {X - 1, 0.0f, -18.5f}, 0.3f);
        // walls, roof, pillars and rails
        for (int s = -1; s <= 1; s += 2) g.wall({s * (X + 1), 0, Z0}, {s * (X + 1), 0, Z1}, H, 0.5f, DC_TILE_DK, {}, DC_METAL_DK);
        g.wall({-X - 1, 0, Z0}, {X + 1, 0, Z0}, H, 0.5f, DC_TILE_DK, {}, DC_METAL_DK);
        g.wall({-X - 1, 0, Z1}, {X + 1, 0, Z1}, H, 0.5f, DC_TILE_DK, {}, DC_METAL_DK);
        g.ceilingSlab(-X - 1, Z0, X + 1, Z1, H, DC_CONCRETE_DK);
        for (float z = -24; z <= 24; z += 8) for (int s = -1; s <= 1; s += 2) g.pillar({s * (X - 1.0f), -1.0f, z}, H + 1.0f, 0.45f, DC_CONCRETE, DC_METAL_DK);
        for (float z = -24; z <= 24; z += 8) g.deco({0, H - 0.5f, z}, {X, 0.18f, 0.18f}, DC_METAL_DK, 0);
        for (float z = -26; z <= 26; z += 6.5f) { g.lamp({-6.0f, H - 1.5f, z}, 14.0f, {0.5f, 0.9f, 1.0f}, 0.7f, 1, 0.2f); g.lamp({6.0f, H - 1.5f, z + 3.0f}, 14.0f, {0.4f, 1.0f, 0.8f}, 0.7f, 1); }
        for (float z = -26; z <= 26; z += 6.5f) { g.fluorescent({-6.0f, H - 1.0f, z}, 2.0f, 0, 5.0f, 0.4f, 2); g.fluorescent({6.0f, H - 1.0f, z + 3}, 2.0f, 0, 5.0f, 0.4f, 2); }
        g.b.textCentered("DON'T SPLASH", {0, 6.0f, 29.4f}, {-1, 0, 0}, {0, 1, 0}, 0.2f, DC_NEON_BLUE, true);
        g.b.textCentered("THE WATER BITES", {0, 4.4f, 29.4f}, {-1, 0, 0}, {0, 1, 0}, 0.06f, DC_RED, true);
        g.b.textCentered("EXIT", {0, 5.0f, -29.4f}, {1, 0, 0}, {0, 1, 0}, 0.2f, DC_GREEN, true);
        // chains and drips for mood
        for (int i = 0; i < 14; ++i) { const float x = -11 + (i % 7) * 3.5f, z = -20 + (i / 7) * 36.0f; g.pipe({x, H, z}, {x, 4.0f + (i % 3), z}, 0.05f, DC_RUST); }
        g.lamp({0, 1.0f, 23.0f}, 9.0f, {1.0f, 0.9f, 0.7f}, 0.9f, 3);
        g.lamp({0, 1.0f, -24.0f}, 9.0f, {0.4f, 1.0f, 0.5f}, 0.9f, 3);
        g.lamp({0, kWaterY + 0.5f, 0}, 22.0f, {0.1f, 0.5f, 0.6f}, 1.2f, 4);
        for (MapLight& l : g.lights) l.pos += O_;
        g.b.setTransform(glm::mat4(1.0f));
        map_.take(g);
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        round_ = 1;
        resetRound(c);
        c.items->clear();
        c.gore->clear();
        c.teleport(O_ + vec3(0, 0, 22));
        banner_ = 4.0f;
        bannerLine_ = "ROUND 1";
        crossed_ = 0;
        mako_.pos = O_ + vec3(0, kWaterY, 0);
        mako_.yaw = 0;
        swimming_ = 0;
    }

    bool takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& i) override {
        if (!dirty_) return false;
        dirty_ = false;
        DecorMesh scratch;
        DecorBuilder b(&scratch);
        for (const Plat& pl : pl_) if (pl.state != GONE) b.colliderBox(pl.pos + vec3(0, -0.2f + pl.sink, 0), {1.3f, 0.2f, 1.3f}, 0);
        p = b.collisionPositions();
        i = b.collisionIndices();
        return true;
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) { if (phase_ == P_DYING && !won_) maker(c, true); return; }
        banner_ = std::max(0.0f, banner_ - c.dt);
        const float dt = c.dt;
        // which platform you stand on
        const vec3 foot = c.head - vec3(0, 0.9f, 0);
        int stand = -1;
        for (size_t i = 0; i < pl_.size(); ++i) {
            const Plat& p = pl_[i];
            if (p.state == GONE) continue;
            if (std::fabs(c.head.x - p.pos.x) < 1.45f && std::fabs(c.head.z - p.pos.z) < 1.45f && c.head.y - (p.pos.y + p.sink) < 2.0f && c.head.y > p.pos.y + p.sink) stand = (int)i;
        }
        // hands count too: a hand on a platform wakes it
        for (int h = 0; h < 2; ++h) for (size_t i = 0; i < pl_.size(); ++i) {
            Plat& p = pl_[i];
            if (p.state == SOLID && std::fabs(c.hands[h].pos.x - p.pos.x) < 1.35f && std::fabs(c.hands[h].pos.z - p.pos.z) < 1.35f && std::fabs(c.hands[h].pos.y - (p.pos.y + p.sink)) < 0.25f) touch(p, c);
        }
        if (stand >= 0 && pl_[stand].state == SOLID) touch(pl_[stand], c);
        standing_ = stand;
        for (Plat& p : pl_) updatePlat(p, c);
        // on the decks?
        const bool onStart = c.head.z > O_.z + 17.4f, onExit = c.head.z < O_.z - 18.6f;
        const bool inWater = !onStart && !onExit && stand < 0 && c.head.y < foot.y + 2.0f && c.head.y < 0.55f + 0.0f + O_.y;
        swimming_ = inWater ? swimming_ + dt : 0.0f;
        if (inWater && swimming_ < dt * 2) { c.sfx(SND_SPLASH, c.head, 1.0f); splashAt_ = c.head; splashT_ = 1.0f; }
        maker(c, false);
        bots(c);
        if (swimming_ > 1.3f) kill(c, "swallowed");
        // breach warning
        if (stand >= 0) {
            standT_ += dt;
            if (standT_ > breachAfter() && breachT_ <= 0) { breachT_ = 1.5f; breachAt_ = pl_[stand].pos; c.sfx(SND_SONAR, c.head, 0.8f); breachPlat_ = stand; }
        } else standT_ = 0;
        if (breachT_ > 0) {
            breachT_ -= dt;
            mako_.target = breachAt_;
            if (breachT_ <= 0) {
                // it leaps: gets you if you are still on that platform (or next to it)
                c.sfx(SND_ROAR, breachAt_, 1.0f);
                c.sfx(SND_SPLASH, breachAt_, 1.0f);
                splashAt_ = breachAt_; splashT_ = 1.0f;
                breachJump_ = 0.9f;
                if (xzDist(c.head, breachAt_) < 2.2f && c.head.y > breachAt_.y) kill(c, "breach");
                standT_ = 0;
            }
        }
        breachJump_ = std::max(0.0f, breachJump_ - dt);
        // reached the exit deck
        if (onExit && phase_ == P_PLAY) {
            ++crossed_;
            c.prog->quest(Q_SPLASH_ROUNDS);
            c.prog->stat(Progress::S_SPLASH);
            c.sfxUi(SND_BELL, 0.9f);
            if (round_ >= kRounds) {
                report_.won = true;
                report_.title = "ALL SEVEN CROSSED";
                report_.xp = 150 + crossed_ * 25;
                report_.scraps = 120;
                report_.research = 10;
                report_.lines = {"ROUNDS: 7 / 7", "THE MAKO WENT HUNGRY"};
                finish(c, true);
            } else {
                ++round_;
                resetRound(c);
                c.teleport(O_ + vec3(0, 0, 22));
                banner_ = 3.0f;
                bannerLine_ = "ROUND " + std::to_string(round_);
                bannerSub_ = "THE MAKO IS FASTER";
            }
        }
        splashT_ = std::max(0.0f, splashT_ - dt);
        fwd_ = c.fwd;
        if (c.head.y < O_.y - 6) kill(c, "fell");
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        for (const Plat& p : pl_) {
            if (p.state == GONE) continue;
            const float shake = p.state == STANDING ? std::sin(time * 55.0f) * 0.015f * (1.0f - p.timer / std::max(p.delay, 0.01f)) : 0.0f;
            const int col = p.state == STANDING ? DC_AMBER : p.fake ? DC_METAL : DC_METAL;
            const vec3 c = p.pos + vec3(shake, -0.2f + p.sink, shake);
            b.box(c, {1.3f, 0.2f, 1.3f}, 0, col);
            b.box(c + vec3(0, 0.205f, 0), {1.1f, 0.004f, 1.1f}, 0, p.state == STANDING ? DC_ORANGE : DC_METAL_DK);
            b.box(c + vec3(0, 0.0f, 0), {1.34f, 0.04f, 1.34f}, 0, DC_HAZARD);
            if (p.sink < -0.1f) b.box(vec3(p.pos.x, kWaterY + 0.01f, p.pos.z), {1.6f + p.sink * 0.1f, 0.004f, 1.6f + p.sink * 0.1f}, 0, DC_WATER, true);
        }
        // ripples of whatever just splashed
        if (splashT_ > 0) {
            const float r = (1.0f - splashT_) * 3.0f + 0.2f;
            for (int k = 0; k < 12; ++k) { const float a = k * 0.5236f; b.box(vec3(splashAt_.x + std::cos(a) * r, kWaterY + 0.02f, splashAt_.z + std::sin(a) * r), {0.22f, 0.02f, 0.05f}, a + 1.5708f, DC_WHITE, true); }
            for (int k = 0; k < 6; ++k) b.box(splashAt_ + vec3(std::cos(k * 1.7f) * 0.3f, (1.0f - splashT_) * 1.8f * (0.4f + 0.2f * k) - (1.0f - splashT_) * (1.0f - splashT_) * 2.0f * k * 0.3f, std::sin(k * 1.7f) * 0.3f), {0.06f, 0.06f, 0.06f}, 0, DC_WATER, true);
        }
        // the Mako: a fin cutting the surface, or the whole beast when it leaps
        const float out = breachJump_ > 0 ? std::sin((1.0f - breachJump_ / 0.9f) * 3.14159f) : 0.0f;
        drawMonster(b, M_MAKO, vec3(mako_.pos.x, kWaterY - 0.4f + out * 2.6f, mako_.pos.z), mako_.yaw, time, std::max(out, breachT_ > 0 ? 0.3f : 0.0f), out);
        // the bots
        for (const Bot& bt : bots_) if (bt.alive) { ApeFigure f = bt.ape.fig; f.mouth = bt.hopping ? 0.5f : 0; drawApe(b, f, eye); }
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, bannerLine_, bannerSub_, DC_CYAN, std::min(1.0f, banner_));
        if (phase_ == P_DYING && !won_) drawJumpscare(b, M_MAKO, eye, fwd_, deathCamT());
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "YOU MADE IT", "", DC_GREEN, 1.0f);
        if (breachT_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, "MOVE!", "", DC_RED, 1.0f);
    }

    std::vector<std::string> hud(const vec3&) const override {
        char s[48];
        std::vector<std::string> l = {"DON'T SPLASH"};
        std::snprintf(s, sizeof s, "ROUND %d / %d", round_, kRounds);
        l.push_back(s);
        std::snprintf(s, sizeof s, "MAKO SPEED x%.1f", makoSpeed() / 3.0f);
        l.push_back(s);
        int alive = 0;
        for (const Bot& b : bots_) alive += b.alive;
        std::snprintf(s, sizeof s, "APES LEFT %d", alive + 1);
        l.push_back(s);
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.55f;
        s.clear = glm::vec4(0.0f, 0.02f, 0.03f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    bool darkFlashlight() const override { return false; }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override { (void)o; (void)d; mako_.stun = 2.5f; }

private:
    enum PState { SOLID, STANDING, SINKING, GONE };
    struct Plat { vec3 pos; int state = SOLID; float timer = 0, delay = 3.0f, sink = 0; bool fake = false; int row = 0, col = 0; };
    struct Mako { vec3 pos{0}, target{0}; float yaw = 0, stun = 0; };
    struct Bot { BotApe ape; int row = -1, col = 1; float hop = 0, wait = 0; bool alive = true, hopping = false, safe = false; vec3 from{0}, to{0}; };

    float makoSpeed() const { return 3.0f + 0.95f * (round_ - 1); }
    float breachAfter() const { return std::max(1.6f, 5.5f - 0.55f * round_); }
    float sinkDelay() const { return std::max(0.9f, 3.0f - 0.32f * round_); }

    void resetRound(ModeCtx& c) {
        pl_.clear();
        for (int r = 0; r < kRows; ++r) for (int k = 0; k < kCols; ++k) {
            Plat p;
            p.pos = O_ + vec3((k - 1) * 3.9f, 0.0f, 16.0f - r * 4.0f);
            p.row = r; p.col = k;
            p.delay = sinkDelay() + (rng_.f() - 0.5f) * 0.6f;
            p.fake = round_ >= 3 && rng_.chance(0.1f + 0.03f * round_);
            if (p.fake) p.delay = 0.5f;
            pl_.push_back(p);
        }
        dirty_ = true;
        bots_.clear();
        for (int i = 0; i < 3; ++i) {
            Bot b;
            b.ape.fig.look = botLook(i + 2);
            b.ape.place(O_ + vec3(-8 + i * 2.0f, 0, 22 + (i % 2)), 3.14159f);
            b.col = i;
            b.wait = 1.0f + i * 0.9f;
            b.ape.fig.useHands = false;
            bots_.push_back(b);
        }
        standing_ = -1; standT_ = 0; breachT_ = 0; swimming_ = 0;
        if (round_ == 1) rng_ = Rng(c.rng ? c.rng->next() : 17u);
    }

    void touch(Plat& p, ModeCtx& c) {
        if (p.state != SOLID) return;
        p.state = STANDING;
        p.timer = p.delay;
        c.sfx(SND_CRACK, p.pos, 0.6f, 0.8f + 0.1f * (round_ % 3));
    }
    void updatePlat(Plat& p, ModeCtx& c) {
        if (p.state == STANDING) {
            p.timer -= c.dt;
            if (p.timer <= 0) { p.state = SINKING; c.sfx(SND_SPLASH, p.pos, 0.5f, 0.7f); }
        } else if (p.state == SINKING) {
            p.sink -= c.dt * 1.8f;
            dirty_ = true;
            if (p.sink < -2.0f) { p.state = GONE; dirty_ = true; }
        }
    }

    void maker(ModeCtx& c, bool dying) {
        const float dt = c.dt;
        mako_.stun = std::max(0.0f, mako_.stun - dt);
        vec3 goal = c.head;
        if (breachT_ > 0) goal = breachAt_;
        goal.y = kWaterY;
        const float sp = mako_.stun > 0 ? 0.0f : (dying ? 0.0f : makoSpeed());
        vec3 d = flat(goal - mako_.pos);
        const float l = glm::length(d);
        if (l > 0.5f) { d /= l; mako_.pos += d * std::min(l, sp * dt); mako_.yaw = std::atan2(d.x, d.z); }
        // bots near the surface get eaten
    }

    void bots(ModeCtx& c) {
        const float dt = c.dt;
        for (Bot& b : bots_) {
            if (!b.alive) continue;
            if (b.safe) { b.ape.fig.lookAt = c.head; continue; }
            if (!b.hopping) {
                b.wait -= dt;
                if (b.wait <= 0) {
                    // pick the next row; a bot may pick a platform that is about to go
                    const int nr = b.row + 1;
                    if (nr >= kRows) { b.hopping = true; b.hop = 0; b.from = b.ape.nav.pos; b.to = O_ + vec3((b.col - 1) * 3.9f, 0, -22.0f + b.col); b.row = kRows; }
                    else {
                        int col = std::clamp(b.col + rng_.i(3) - 1, 0, kCols - 1);
                        b.col = col;
                        b.from = b.ape.nav.pos;
                        b.to = pl_[nr * kCols + col].pos + vec3(0, 0.0f, 0);
                        b.row = nr;
                        b.hopping = true;
                        b.hop = 0;
                    }
                    b.ape.fig.yaw = std::atan2(b.to.x - b.from.x, b.to.z - b.from.z);
                }
            } else {
                b.hop += dt / 0.7f;
                const float t = std::min(1.0f, b.hop);
                vec3 p = glm::mix(b.from, b.to, t);
                p.y += std::sin(t * 3.14159f) * 1.1f;
                b.ape.nav.pos = p;
                b.ape.fig.pos = p + vec3(0, 0.62f, 0);
                b.ape.fig.useHands = false;
                if (b.hop >= 1.0f) {
                    b.hopping = false;
                    b.wait = rng_.range(0.7f, 1.9f);
                    if (b.row >= kRows) { b.safe = true; continue; }
                    Plat& p2 = pl_[b.row * kCols + b.col];
                    if (p2.state == GONE || p2.state == SINKING) {   // too late: in the water
                        killBot(b, c);
                        continue;
                    }
                    touch(p2, c);
                    if (p2.fake || (round_ >= 4 && rng_.chance(0.06f * round_))) { p2.timer = std::min(p2.timer, 0.6f); b.wait = 1.4f; }
                }
            }
            // a bot standing on a platform that has gone under
            if (!b.hopping && b.row >= 0 && b.row < kRows) {
                const Plat& p = pl_[b.row * kCols + b.col];
                if (p.state == SINKING && p.sink < -0.5f) { killBot(b, c); continue; }
                b.ape.nav.pos = p.pos + vec3(0, p.sink, 0);
                b.ape.fig.pos = b.ape.nav.pos + vec3(0, 0.62f, 0);
                b.ape.fig.lookAt = c.head;
            }
        }
    }

    void killBot(Bot& b, ModeCtx& c) {
        b.alive = false;
        const vec3 at = b.ape.nav.pos;
        splashAt_ = vec3(at.x, kWaterY, at.z); splashT_ = 1.0f;
        mako_.pos = vec3(at.x, kWaterY, at.z + 3.0f);
        c.sfx(SND_SPLASH, at, 1.0f);
        c.sfx(SND_SCREAM_A, at, 0.9f);
        c.sfx(SND_BITE, at, 1.0f);
        ApeFigure f = b.ape.fig;
        f.pos.y = kWaterY + 0.5f;
        c.gore->burst(f, vec3(0, 2, 0));
        c.gore->blood(vec3(at.x, kWaterY + 0.2f, at.z), vec3(0, 1, 0), 50, 4.0f, 1.0f);
    }

    void kill(ModeCtx& c, const char* how) {
        if (phase_ != P_PLAY) return;
        report_.won = false;
        report_.title = "THE MAKO GOT YOU";
        report_.xp = 20 + 25 * crossed_;
        report_.scraps = 10 * crossed_;
        report_.lines = {"ROUNDS CROSSED: " + std::to_string(crossed_) + " / 7"};
        fwd_ = glm::normalize(flat(mako_.pos - c.head) + vec3(0, 0.001f, 0));
        fwd_ = glm::length(flat(fwd_)) > 0.1f ? fwd_ : c.fwd;
        (void)how;
        die(c, "mako", mako_.pos);
        c.sfxUi(SND_ROAR, 1.0f);
        c.sfx(SND_SPLASH, c.head, 1.0f);
    }

    vec3 O_{0};
    std::vector<Plat> pl_;
    std::vector<Bot> bots_;
    Mako mako_;
    bool dirty_ = true;
    int round_ = 1, crossed_ = 0, standing_ = -1, breachPlat_ = -1;
    float standT_ = 0, breachT_ = 0, breachJump_ = 0, swimming_ = 0, banner_ = 0, splashT_ = 0;
    vec3 breachAt_{0}, splashAt_{0}, fwd_{0, 0, -1};
    std::string bannerLine_, bannerSub_;
    Rng rng_{17};
public:
    void tickSplash(float dt) { splashT_ = std::max(0.0f, splashT_ - dt); }
};
}  // namespace

std::unique_ptr<Mode> makeSplashMode() { return std::make_unique<SplashMode>(); }

#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/monsters.h"

using glm::vec3;

// Action Rivalry: an arena shooter. Grab a gun (grip), shoot with the trigger, drink almond water to heal. Five waves of rival apes
// who shoot back. Nowhere to hide for long.
namespace {
constexpr int kWaves = 5;
constexpr float kPlayerHp = 100;

class RivalryMode : public Mode {
public:
    const char* name() const override { return "Action Rivalry"; }
    int zone() const override { return Z_RIVALRY; }
    int door() const override { return D_RIVALRY; }
    int musicId() const override { return MUS_ARENA; }

    void buildMap() override {
        map_ = MapData();
        O_ = zoneOrigin(Z_RIVALRY);
        Geo g(&map_.mesh);
        g.b.setTransform(glm::translate(glm::mat4(1.0f), O_));
        Rng rng(55);
        const float R = 20, H = 12;
        g.floorSlab(-R, -R, R, R, 0, DC_CONCRETE_DK);
        g.ceilingSlab(-R, -R, R, R, H, DC_METAL_DK, 0.4f);
        for (int s = 0; s < 4; ++s) { const float a = s * 1.5708f; g.wall({std::cos(a) * R - std::sin(a) * R, 0, std::sin(a) * R + std::cos(a) * R}, {std::cos(a) * R + std::sin(a) * R, 0, std::sin(a) * R - std::cos(a) * R}, H, 0.6f, DC_TILE_DK, {}, DC_HAZARD); }
        // neon trim
        for (int s = 0; s < 4; ++s) { const float a = s * 1.5708f; const vec3 d(std::cos(a), 0, std::sin(a)), n(-std::sin(a), 0, std::cos(a)); g.deco(d * (R - 0.3f) + vec3(0, 3.0f, 0), {0.06f, 0.06f, R}, s % 2 ? DC_NEON_BLUE : DC_NEON_RED, std::atan2(n.x, n.z) + 1.5708f, true); }
        // cover: crates, concrete blocks, a raised platform in the middle with stairs
        g.solid({0, 1.2f, 0}, {4.0f, 1.2f, 4.0f}, DC_CONCRETE, 0);
        g.stairs({0, 0, 4.0f}, 0, 2.5f, 0.3f, 0.5f, 8, DC_METAL);
        g.stairs({0, 0, -4.0f}, 3.14159f, 2.5f, 0.3f, 0.5f, 8, DC_METAL);
        g.deco({0, 2.55f, 0}, {4.0f, 0.15f, 4.0f}, DC_HAZARD, 0);
        g.deco({0, 3.0f, -3.9f}, {4.0f, 0.4f, 0.1f}, DC_METAL_DK, 0);
        for (int i = 0; i < 14; ++i) {
            const float a = i * 0.449f + 0.3f, r = rng.range(8.0f, 16.0f);
            const vec3 p(std::cos(a) * r, 0, std::sin(a) * r);
            if (i % 3 == 0) g.solid(p + vec3(0, 1.4f, 0), {0.6f, 1.4f, 2.0f}, DC_CONCRETE, a);
            else g.crate(p, rng.range(1.2f, 2.0f), a, i % 2 ? DC_RUST : DC_NEON_BLUE);
        }
        for (float a = 0.8f; a < 6.28f; a += 1.5708f) { g.pillar({std::cos(a) * 12.5f, 0, std::sin(a) * 12.5f}, H, 0.5f, DC_CONCRETE, DC_METAL); g.lamp({std::cos(a) * 9, 8.5f, std::sin(a) * 9}, 15.0f, a < 2 || a > 5 ? vec3(1.0f, 0.4f, 0.3f) : vec3(0.4f, 0.6f, 1.0f), 1.1f, 1, 0.1f); }
        g.lamp({0, 10.0f, 0}, 22.0f, {1.0f, 0.9f, 0.8f}, 0.8f, 2);
        g.b.textCentered("ACTION RIVALRY", {0, 6.0f, 19.6f}, {-1, 0, 0}, {0, 1, 0}, 0.2f, DC_NEON_RED, true);
        g.b.textCentered("NO HIDING", {0, 6.0f, -19.6f}, {1, 0, 0}, {0, 1, 0}, 0.2f, DC_NEON_BLUE, true);
        // gun racks
        g.solid({0, 0.5f, 18.5f}, {1.5f, 0.5f, 0.4f}, DC_METAL_DK, 0);
        g.lamp({0, 3.0f, 17.0f}, 6.0f, {1.0f, 0.9f, 0.5f}, 1.0f, 3);
        for (MapLight& l : g.lights) l.pos += O_;
        g.b.setTransform(glm::mat4(1.0f));
        map_.take(g);
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        if (!built_) {
            built_ = true;
            cw_.setMesh(map_.colPos, map_.colIdx);
            buildGridNav(nav_, cw_, O_ + vec3(-18, 0, -18), O_ + vec3(18, 0, 18), 2.5f, 0.0f);
            buildGridNav(nav_, cw_, O_ + vec3(-3.0f, 2.55f, -3.0f), O_ + vec3(3.0f, 2.55f, 3.0f), 2.0f, 2.55f);
            nav_.autoLink(cw_, 3.6f, 0.22f, 0.7f);
        }
        rng_ = Rng(c.rng ? c.rng->next() : 5u);
        c.items->clear();
        c.gore->clear();
        wave_ = 0;
        kills_ = 0;
        hp_ = kPlayerHp;
        reload_[0] = reload_[1] = 0;
        cd_[0] = cd_[1] = 0;
        prevTrig_[0] = prevTrig_[1] = false;
        c.teleport(O_ + vec3(0, 0, 16));
        c.items->spawn(I_PISTOL, O_ + vec3(-0.8f, 1.2f, 18.4f));
        c.items->spawn(I_SHOTGUN, O_ + vec3(0.8f, 1.2f, 18.4f));
        for (int i = 0; i < 3; ++i) c.items->spawn(I_BOTTLE, O_ + vec3(-1.0f + i * 1.0f, 1.2f, 17.6f));
        startWave(c);
        banner_ = 4.0f;
        bannerLine_ = "ACTION RIVALRY";
        bannerSub_ = "GRAB A GUN. SURVIVE FIVE WAVES.";
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) return;
        const float dt = c.dt;
        banner_ = std::max(0.0f, banner_ - dt);
        fwd_ = c.fwd;
        guns(c);
        drink(c);
        // rivals
        int alive = 0;
        for (Rival& r : rv_) {
            if (!r.alive) continue;
            ++alive;
            rival(r, c);
            if (phase_ != P_PLAY) return;
        }
        if (alive == 0 && !rv_.empty()) {
            c.prog->stat(Progress::S_RIVAL, 0);
            ++wave_;
            c.sfxUi(SND_LEVELUP, 0.8f);
            report_.xp += 30 + wave_ * 10;
            report_.scraps += 15 + wave_ * 8;
            if (wave_ >= kWaves) {
                report_.won = true;
                report_.title = "LAST APE STANDING";
                report_.xp += 120;
                report_.research = 9;
                report_.lines = {"ALL FIVE WAVES CLEARED", "KILLS: " + std::to_string(kills_)};
                finish(c, true);
                return;
            }
            // a fresh bottle for the next wave
            c.items->spawn(I_BOTTLE, O_ + vec3(rng_.range(-6.0f, 6.0f), 1.0f, rng_.range(-6.0f, 6.0f)));
            startWave(c);
            banner_ = 3.0f;
            bannerLine_ = "WAVE " + std::to_string(wave_ + 1);
            bannerSub_ = std::to_string(rv_.size()) + " RIVALS";
        }
        for (float& x : cd_) x = std::max(0.0f, x - dt);
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        for (const Rival& r : rv_) {
            if (!r.alive) continue;
            ApeFigure f = r.ape.fig;
            f.flash = r.flash * 4.0f;
            drawApe(b, f, eye);
            // its gun, and a muzzle flash / laser when it is about to fire
            const vec3 hp = f.hand[1] + vec3(0, 0.08f, 0);
            const vec3 aim = glm::normalize(r.aimAt - hp);
            b.capsule(hp, hp + aim * 0.32f, 0.03f, DC_METAL_DK, 5);
            if (r.windup > 0) b.capsule(hp + aim * 0.32f, hp + aim * std::min(30.0f, glm::length(r.aimAt - hp)), 0.004f, DC_NEON_RED, 3, true);
            if (r.muzzle > 0) b.box(hp + aim * 0.4f, {0.08f, 0.08f, 0.08f}, 0, DC_YELLOW, true);
        }
        for (const Tracer& t : tr_) b.capsule(t.a, t.b, 0.006f, DC_YELLOW, 3, true);
        if (hurt_ > 0.05f) {
            const vec3 f = flat(fwd_);
            (void)f;
        }
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, bannerLine_, bannerSub_, DC_NEON_RED, std::min(1.0f, banner_));
        if (phase_ == P_DYING && !won_) drawBanner(b, eye, fwd_, "YOU WERE SHOT", "", DC_RED, 1.0f);
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "VICTORY", "", DC_GOLD, 1.0f);
        (void)time;
    }

    std::vector<std::string> hud(const vec3&) const override {
        char s[64];
        std::vector<std::string> l = {"ACTION RIVALRY"};
        std::snprintf(s, sizeof s, "HEALTH %d", (int)std::max(0.0f, hp_));
        l.push_back(s);
        std::snprintf(s, sizeof s, "WAVE %d / %d", std::min(wave_ + 1, kWaves), kWaves);
        l.push_back(s);
        int a = 0;
        for (const Rival& r : rv_) a += r.alive;
        std::snprintf(s, sizeof s, "RIVALS %d  KILLS %d", a, kills_);
        l.push_back(s);
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.35f;
        s.clear = glm::vec4(0.02f, 0.01f, 0.03f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    bool darkFlashlight() const override { return false; }
    std::vector<vec3> debugActors() const override { std::vector<vec3> v; for (const Rival& r : rv_) if (r.alive) v.push_back(r.ape.fig.pos); return v; }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override {
        for (Rival& r : rv_) if (r.alive && glm::dot(glm::normalize(r.ape.fig.pos - o), d) > 0.93f) r.stun = 3.0f;
    }

private:
    struct Rival { BotApe ape; float hp = 80, windup = 0, cd = 1.5f, muzzle = 0, flash = 0, stun = 0, strafe = 0, aimT = 0; bool alive = true; vec3 aimAt{0}, goal{0}; int dir = 1; };
    struct Tracer { vec3 a, b; float life; };

    void startWave(ModeCtx& c) {
        rv_.clear();
        const int n = 3 + wave_ * 2;
        for (int i = 0; i < n; ++i) {
            Rival r;
            r.ape.fig.look = botLook(i + wave_);
            r.ape.fig.look.helmet = wave_ >= 2 && i % 2 == 0;
            r.hp = 60 + wave_ * 12;
            const float a = rng_.range(0, 6.28f), rad = rng_.range(14.0f, 17.0f);
            vec3 p = O_ + vec3(std::cos(a) * rad, 0, std::sin(a) * rad);
            if (xzDist(p, c.head) < 9.0f) p = O_ + vec3(-std::cos(a) * rad, 0, -std::sin(a) * rad);
            r.ape.place(p, 0);
            r.cd = rng_.range(1.0f, 2.5f);
            r.dir = rng_.chance(0.5f) ? 1 : -1;
            r.goal = p;
            rv_.push_back(r);
        }
        report_.lines = {"WAVE " + std::to_string(wave_ + 1)};
    }

    void guns(ModeCtx& c) {
        tr_.erase(std::remove_if(tr_.begin(), tr_.end(), [&](Tracer& t) { t.life -= c.dt; return t.life <= 0; }), tr_.end());
        for (int h = 0; h < 2; ++h) {
            Item* it = c.items->held(h);
            const bool trig = c.hands[h].shooting();
            const bool edge = trig && !prevTrig_[h];
            prevTrig_[h] = trig;
            reload_[h] = std::max(0.0f, reload_[h] - c.dt);
            if (!it || (it->kind != I_PISTOL && it->kind != I_SHOTGUN)) continue;
            if (it->ammo <= 0 && reload_[h] <= 0) { it->ammo = it->kind == I_PISTOL ? 12 : 6; c.sfx(SND_CLICK, it->pos, 0.8f); }
            if (!edge || cd_[h] > 0 || reload_[h] > 0) continue;
            if (it->ammo <= 0) { c.sfx(SND_EMPTY, it->pos, 0.8f); continue; }
            --it->ammo;
            if (it->ammo == 0) reload_[h] = 1.6f;
            const bool shot = it->kind == I_SHOTGUN;
            cd_[h] = shot ? 0.9f : 0.22f;
            const vec3 o = c.hands[h].pos + c.hands[h].forward() * 0.25f, fw = glm::normalize(c.hands[h].forward());
            c.sfx(shot ? SND_SHOTGUN : SND_SHOT, o, 1.0f);
            c.haptic(h, shot ? 1.0f : 0.7f);
            noise_ = 1;
            const int pellets = shot ? 7 : 1;
            for (int p = 0; p < pellets; ++p) {
                vec3 d = fw;
                if (shot) d = glm::normalize(fw + rng_.unit() * 0.07f);
                fire(c, o, d, shot ? 16.0f : 36.0f, shot ? 22.0f : 60.0f);
            }
        }
    }
    void fire(ModeCtx& c, const vec3& o, const vec3& d, float dmg, float range) {
        float best = range;
        Rival* hit = nullptr;
        bool head = false;
        CastHit wh;
        if (c.world && c.world->sphereCast(o, 0.0f, d, range, wh)) best = wh.distance;
        for (Rival& r : rv_) {
            if (!r.alive) continue;
            const vec3 hp = apeHeadPos(r.ape.fig), cp = r.ape.fig.pos;
            auto ray = [&](const vec3& ctr, float rad) { const vec3 oc = ctr - o; const float t = glm::dot(oc, d); if (t < 0 || t > best) return -1.0f; const float dd = glm::length(oc - d * t); return dd < rad ? t : -1.0f; };
            const float th = ray(hp, 0.2f * r.ape.fig.scale), tc = ray(cp, 0.5f * r.ape.fig.scale);
            if (th >= 0 && th < best) { best = th; hit = &r; head = true; }
            else if (tc >= 0 && tc < best) { best = tc; hit = &r; head = false; }
        }
        tr_.push_back({o, o + d * best, 0.06f});
        if (hit) {
            hit->hp -= head ? dmg * 2.2f : dmg;
            hit->flash = 0.2f;
            c.gore->blood(o + d * best, -d, 10, 3.0f, 0.5f);
            c.sfxUi(SND_HITMARK, 0.7f);
            if (hit->hp <= 0) {
                hit->alive = false;
                ++kills_;
                c.prog->quest(Q_RIVALRY_KILLS);
                c.prog->stat(Progress::S_KILLS);
                hit->ape.fig.hasHead = true;
                c.gore->burst(hit->ape.fig, d * 4.0f);
                c.sfx(SND_SPLAT, hit->ape.fig.pos, 1.0f);
                c.sfx(SND_SCREAM_B, hit->ape.fig.pos, 0.8f);
                if (rng_.chance(0.22f)) c.items->spawn(I_BOTTLE, hit->ape.fig.pos + vec3(0, 0.4f, 0), vec3(0, 3, 0));
            }
        } else if (c.world) {
            c.gore->splat(wh.point, wh.normal, 0.18f, false);
        }
    }
    void drink(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            const Item* it = c.items->held(h);
            if (!it || it->kind != I_BOTTLE) continue;
            if (glm::length(c.hands[h].pos - (c.head + vec3(0, -0.12f, 0))) < 0.3f) {
                const int id = it->id;
                if (Item* m = c.items->find(id)) { m->gone = true; m->heldBy = -1; }
                hp_ = std::min(kPlayerHp, hp_ + 45);
                c.sfx(SND_GURGLE, c.head, 0.6f, 1.4f);
                c.haptic(h, 0.4f);
            }
        }
    }

    void rival(Rival& r, ModeCtx& c) {
        const float dt = c.dt;
        r.flash = std::max(0.0f, r.flash - dt);
        r.muzzle = std::max(0.0f, r.muzzle - dt);
        r.stun = std::max(0.0f, r.stun - dt);
        const vec3 p = r.ape.nav.pos;
        const float dist = glm::length(flat(c.head - p));
        r.ape.fig.lookAt = c.head;
        if (r.stun > 0) { r.ape.speed = 0; return; }
        const bool los = canSee(c.world, apeHeadPos(r.ape.fig), c.head);
        // movement: close in to a comfortable range, then strafe around the player
        vec3 goal = p;
        if (!los || dist > 15.0f) goal = c.head;
        else if (dist < 6.0f) goal = p + flatDir(c.head, p) * 4.0f;
        else { r.strafe -= dt; if (r.strafe <= 0) { r.strafe = rng_.range(1.0f, 2.5f); r.dir = -r.dir; } const vec3 side = glm::cross(flatDir(p, c.head), vec3(0, 1, 0)); goal = p + side * (float)r.dir * 4.0f; }
        if (xzDist(r.goal, goal) > 1.0f || r.ape.arrived(r.goal, 0.7f)) r.goal = goal;
        r.ape.walk(nav_, c.world, r.goal, 3.4f + wave_ * 0.15f, dt, 0);
        r.ape.fig.yaw = yawOf(flatDir(r.ape.nav.pos, c.head));
        // shooting
        r.cd -= dt;
        r.aimAt = c.head + vec3(0, -0.2f, 0);
        if (los && dist < 24.0f) {
            if (r.cd <= 0 && r.windup <= 0) { r.windup = 0.55f; }
            if (r.windup > 0) {
                r.windup -= dt;
                if (r.windup <= 0) {
                    r.cd = rng_.range(1.1f, 2.0f) - wave_ * 0.1f;
                    r.muzzle = 0.08f;
                    const vec3 hp = r.ape.fig.hand[1];
                    c.sfx(SND_SHOT, hp, 0.9f);
                    const bool hitYou = rng_.f() < std::clamp(0.62f - dist * 0.014f - speedNow(c) * 0.04f, 0.15f, 0.75f);
                    tr_.push_back({hp, hitYou ? c.head + vec3(0, -0.2f, 0) : c.head + rng_.unit() * 1.2f, 0.08f});
                    if (hitYou) {
                        hp_ -= 9 + wave_ * 2;
                        hurt_ = 1.0f;
                        shake_ = 0.4f;
                        c.haptic(-1, 0.9f);
                        c.sfxUi(SND_HIT, 0.8f);
                        if (hp_ <= 0) {
                            fwd_ = glm::normalize(flat(r.ape.nav.pos - c.head) + vec3(0, 0.001f, 0));
                            report_.won = false;
                            report_.title = "YOU WERE SHOT";
                            report_.xp += 10 + kills_ * 8;
                            report_.scraps += kills_ * 5;
                            report_.lines = {"WAVE " + std::to_string(wave_ + 1) + " / 5", "KILLS: " + std::to_string(kills_)};
                            die(c, "shot", r.ape.nav.pos);
                        }
                    }
                }
            }
        } else r.windup = 0;
    }
    float speedNow(ModeCtx& c) { const float s = glm::length(flat(c.head - prevHead_)) / std::max(c.dt, 1e-4f); prevHead_ = c.head; return s; }

    vec3 O_{0};
    NavGraph nav_;
    CollisionWorld cw_;
    bool built_ = false, prevTrig_[2] = {false, false};
    std::vector<Rival> rv_;
    std::vector<Tracer> tr_;
    int wave_ = 0, kills_ = 0;
    float hp_ = 100, banner_ = 0, reload_[2] = {0, 0}, cd_[2] = {0, 0}, noise_ = 0;
    std::string bannerLine_, bannerSub_;
    vec3 fwd_{0, 0, -1}, prevHead_{0};
    Rng rng_{5};
};
}  // namespace

std::unique_ptr<Mode> makeRivalryMode() { return std::make_unique<RivalryMode>(); }

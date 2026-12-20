#include <cstdio>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/monsters.h"
#include "ape/warehouse.h"

using glm::vec3;

// Be the Monster: you are the Ripper. Six survivors hide in the warehouse; a sonar ping every 45 seconds shows where they are.
// Grab with the grips; pull two hands apart on a head, an arm or the waist; throw them into walls.
namespace {
constexpr float kRunTime = 120.0f, kSonarEvery = 45.0f, kSonarShow = 7.0f;
constexpr int kSurvivors = 6;

class MonsterMode : public Mode {
public:
    const char* name() const override { return "Be the Monster"; }
    int zone() const override { return Z_WAREHOUSE; }
    int door() const override { return D_MONSTER; }
    int musicId() const override { return MUS_MONSTER; }
    bool playerVisible() const override { return false; }
    void buildMap() override { buildWarehouse(map_, info_); }

    void begin(ModeCtx& c) override {
        startRun(c);
        sent_ = false;
        ensureNav();
        rng_ = Rng(c.rng ? c.rng->next() : 5u);
        sv_.clear();
        std::vector<vec3> spots = info_.hideSpots;
        for (size_t i = spots.size(); i > 1; --i) std::swap(spots[i - 1], spots[rng_.i((int)i)]);
        for (int i = 0; i < kSurvivors; ++i) {
            Surv s;
            s.id = i;
            s.fig.look = botLook(i);
            s.fig.hasLook = false;
            const vec3 p = spots[i % spots.size()];
            s.place(p, rng_.range(0, 6.28f));
            s.spot = p;
            s.fig.pos = s.nav.pos + vec3(0, 0.62f, 0);
            s.wander = rng_.range(6.0f, 14.0f);
            sv_.push_back(s);
        }
        kills_ = 0;
        pingT_ = 2.0f;
        sonarT_ = 0;
        held_[0] = held_[1] = -1;
        part_ = P_NONE;
        c.teleport(info_.monsterStart);
        c.items->clear();
        c.gore->clear();
        banner_ = 4.0f;
        prevGrip_[0] = prevGrip_[1] = false;
        punchCd_[0] = punchCd_[1] = 0;
        first_ = true;
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ == P_ENDED) return;
        banner_ = std::max(0.0f, banner_ - c.dt);
        const bool play = phase_ == P_PLAY;
        const float left = kRunTime - t_;
        if (play) {
            pingT_ -= c.dt;
            if (pingT_ <= 0) {
                pingT_ = kSonarEvery;
                sonarT_ = kSonarShow;
                c.sfxUi(SND_SONAR, 0.8f);
                c.haptic(-1, 0.4f);
            }
            sonarT_ = std::max(0.0f, sonarT_ - c.dt);
            hands(c);
            for (Surv& s : sv_) aiSurvivor(s, c);
            int alive = 0;
            for (const Surv& s : sv_) alive += s.alive;
            if (alive == 0) { endRun(c, true); return; }
            if (left <= 0) endRun(c, kills_ >= 4);
        }
        // blood trails from the wounded
        for (Surv& s : sv_) if (s.alive && s.bleed > 0) {
            s.bleed -= c.dt;
            if (rng_.chance(c.dt * 8)) c.gore->blood(s.fig.pos, vec3(0, -1, 0), 2, 1.0f, 0.3f);
            s.hp -= c.dt * 4.0f;
            if (s.hp <= 0) killBurst(s, c, vec3(0), "bled out");
        }
        first_ = false;
    }

    bool takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& i) override { if (sent_) return false; sent_ = true; warehouseShutterCollision(info_, p, i); return true; }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        warehouseShutter(b, info_, 0);
        for (const Surv& s : sv_) if (s.alive) {
            ApeFigure f = s.fig;
            f.mouth = s.state == S_HELD || s.state == S_THROWN ? 1.0f : (s.state == S_FLEE ? 0.6f : 0.0f);
            if (s.state == S_HIDE) f.pos.y -= 0.12f;
            drawApe(b, f, eye);
        }
        // the claws: one forearm from each shoulder
        if (phase_ != P_ENDED) {
            for (int h = 0; h < 2; ++h) {
                if (!cl_[h].active) continue;
                const vec3 sh = head_ + vec3(0, -0.28f, 0) + vec3(h == 0 ? -0.26f : 0.26f, 0, 0);
                drawClaw(b, sh, cl_[h].pos, cl_[h].rot, 1.0f - cl_[h].squeeze, skin_);
            }
        }
        // the sonar ring: arrows around your head pointing at the survivors
        if (sonarT_ > 0 && phase_ == P_PLAY) {
            const float a = std::min(1.0f, sonarT_ / 1.2f);
            for (const Surv& s : sv_) if (s.alive) {
                const vec3 d = glm::normalize(s.fig.pos - head_);
                const vec3 at = head_ + d * 1.05f;
                const float dist = glm::length(s.fig.pos - head_);
                const float pulse = 0.5f + 0.5f * std::sin(time * 8 + s.id);
                b.capsule(at - d * 0.05f, at + d * 0.07f * (0.7f + 0.3f * a), 0.013f + 0.004f * pulse, DC_NEON_RED, 5, true);
                b.capsule(at + d * 0.07f, at + d * 0.03f + glm::normalize(glm::cross(d, vec3(0, 1, 0))) * 0.035f, 0.007f, DC_NEON_RED, 4, true);
                b.capsule(at + d * 0.07f, at + d * 0.03f - glm::normalize(glm::cross(d, vec3(0, 1, 0))) * 0.035f, 0.007f, DC_NEON_RED, 4, true);
                char t[16];
                std::snprintf(t, sizeof t, "%dM", (int)dist);
                const vec3 fw = glm::normalize(eye - at), rt = glm::normalize(glm::cross(vec3(0, 1, 0), fw));
                b.textCentered(t, at + vec3(0, 0.05f, 0), rt, vec3(0, 1, 0), 0.0035f, DC_WHITE, true);
            }
        }
        if (banner_ > 0) drawBanner(b, eye, fwd_, "YOU ARE THE RIPPER", "TEAR THEM APART", DC_BLOOD_BRIGHT, std::min(1.0f, banner_));
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "THE HUNT IS OVER", "", DC_BLOOD_BRIGHT, 1.0f);
        if (phase_ == P_DYING && !won_) drawBanner(b, eye, fwd_, "THEY ESCAPED", "", DC_STONE, 1.0f);
    }

    std::vector<std::string> hud(const vec3&) const override {
        char b[64];
        std::vector<std::string> l = {"RIPPER"};
        const int left = (int)std::max(0.0f, kRunTime - t_);
        std::snprintf(b, sizeof b, "TIME %d:%02d", left / 60, left % 60);
        l.push_back(b);
        std::snprintf(b, sizeof b, "KILLS %d/%d", kills_, kSurvivors);
        l.push_back(b);
        std::snprintf(b, sizeof b, "SONAR %ds", (int)std::ceil(pingT_));
        l.push_back(b);
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.45f;
        s.clear = glm::vec4(0.012f, 0.004f, 0.004f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    bool darkFlashlight() const override { return false; }
    std::vector<vec3> debugActors() const override { std::vector<vec3> v; for (const Surv& s : sv_) if (s.alive) v.push_back(s.fig.pos); return v; }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override {
        for (Surv& s : sv_) if (s.alive && glm::dot(glm::normalize(s.fig.pos - o), d) > 0.95f) s.stun = 3.0f;
    }

private:
    enum SurvState { S_HIDE, S_WANDER, S_FLEE, S_HELD, S_THROWN, S_DOWN };
    enum Part { P_NONE, P_HEAD, P_ARM_L, P_ARM_R, P_WAIST };
    struct Surv : BotApe {
        int state = S_HIDE;
        vec3 spot{0};
        float wander = 8, fleeT = 0, fleeRepick = 0, bleed = 0, scream = 0, down = 0;
        int goal = -1;
    };

    void ensureNav() {
        if (built_) return;
        built_ = true;
        cw_.setMesh(map_.colPos, map_.colIdx);
        nav_.clear();
        buildGridNav(nav_, cw_, info_.lo, info_.hi, 2.0f, 0.0f);
        nav_.autoLink(cw_, 3.2f, 0.22f, 0.7f);
    }

    void endRun(ModeCtx& c, bool win) {
        report_.won = win;
        report_.title = win ? "HUNT COMPLETE" : "THEY GOT AWAY";
        report_.xp = kills_ * 35 + (win ? 60 : 10);
        report_.scraps = kills_ * 12 + (win ? 25 : 0);
        report_.research = win ? 6 : 0;
        char b[64];
        std::snprintf(b, sizeof b, "SURVIVORS TORN APART: %d / %d", kills_, kSurvivors);
        report_.lines = {b};
        c.prog->stat(Progress::S_KILLS, 0);
        finish(c, win);
    }

    // survivors that are close enough for a hand to hold
    int nearSurv(const vec3& p, float r) const {
        int best = -1;
        float bd = r;
        for (size_t i = 0; i < sv_.size(); ++i) {
            const Surv& s = sv_[i];
            if (!s.alive || s.state == S_HELD || s.state == S_THROWN) continue;
            const float d = std::min(glm::length(s.fig.pos - p), glm::length(apeHeadPos(s.fig) - p));
            if (d < bd) { bd = d; best = (int)i; }
        }
        return best;
    }

    void killBurst(Surv& s, ModeCtx& c, const vec3& vel, const char*) {
        if (!s.alive) return;
        s.alive = false;
        s.fig.hasHead = true;
        c.gore->burst(s.fig, vel);
        c.sfx(SND_SPLAT, s.fig.pos, 1.0f);
        c.sfx(SND_SQUELCH, s.fig.pos, 0.9f);
        c.sfx(SND_SCREAM_B, s.fig.pos, 0.7f);
        ++kills_;
        c.prog->quest(Q_KILL_SURVIVORS);
        c.prog->stat(Progress::S_KILLS);
        c.haptic(-1, 0.8f);
        shake_ = std::max(shake_, 0.5f);
        for (int h = 0; h < 2; ++h) if (held_[h] == s.id) held_[h] = -1;
        if (partOwner_ == s.id) part_ = P_NONE;
    }

    void hands(ModeCtx& c) {
        head_ = c.head;
        fwd_ = c.fwd;
        for (int h = 0; h < 2; ++h) cl_[h] = c.hands[h];
        skin_ = 0;
        for (int h = 0; h < 2; ++h) {
            const HandIn& hd = c.hands[h];
            punchCd_[h] = std::max(0.0f, punchCd_[h] - c.dt);
            const bool grip = hd.gripping();
            // grab
            if (grip && !prevGrip_[h] && held_[h] < 0) {
                const int other = held_[1 - h];
                const int i = nearSurv(hd.pos, 0.75f);
                if (i >= 0 && other < 0) {            // first hand: pick the whole survivor up
                    held_[h] = i;
                    sv_[i].state = S_HELD;
                    c.sfx(SND_SQUELCH, hd.pos, 0.5f);
                    c.sfx(SND_SCREAM_A, hd.pos, 0.9f);
                    c.haptic(h, 0.7f);
                } else if (other >= 0) {              // second hand: take hold of a part to pull it away
                    Surv& s = sv_[other];
                    const float dh = glm::length(apeHeadPos(s.fig) - hd.pos);
                    const float dl = glm::length(apeShoulder(s.fig, 0) - hd.pos), dr = glm::length(apeShoulder(s.fig, 1) - hd.pos);
                    const float dw = glm::length(apeWaist(s.fig) - hd.pos);
                    float best = 0.6f;
                    Part p = P_NONE;
                    if (s.fig.hasHead && dh < best) { best = dh; p = P_HEAD; }
                    if (s.fig.hasArm[0] && dl < best) { best = dl; p = P_ARM_L; }
                    if (s.fig.hasArm[1] && dr < best) { best = dr; p = P_ARM_R; }
                    if (dw < best) { best = dw; p = P_WAIST; }
                    if (p != P_NONE) {
                        part_ = p;
                        held_[h] = other;
                        partHand_ = h;
                        partOwner_ = s.id;
                        sep0_ = glm::length(c.hands[0].pos - c.hands[1].pos);
                        c.haptic(h, 0.6f);
                    }
                }
            }
            // release: throw
            if (!grip && prevGrip_[h] && held_[h] >= 0) {
                Surv& s = sv_[held_[h]];
                held_[h] = -1;
                if (part_ != P_NONE && partOwner_ == s.id) part_ = P_NONE;
                const bool otherHolds = held_[1 - h] == s.id;
                if (!otherHolds) {
                    s.state = S_THROWN;
                    s.vel = hd.vel * 1.15f;
                    s.airborne = true;
                    c.sfx(SND_THUD, hd.pos, 0.4f);
                }
            }
            if (!grip && prevGrip_[h] && part_ != P_NONE && partHand_ == h) part_ = P_NONE;
            prevGrip_[h] = grip;
            // punches
            if (!grip && punchCd_[h] <= 0 && glm::length(hd.vel) > 4.8f) {
                const int i = nearSurv(hd.pos, 0.55f);
                if (i >= 0) {
                    Surv& s = sv_[i];
                    punchCd_[h] = 0.35f;
                    s.hp -= 25 + glm::length(hd.vel) * 3.0f;
                    c.sfx(SND_HIT, s.fig.pos, 1.0f);
                    c.gore->blood(s.fig.pos, glm::normalize(hd.vel), 14, 4.0f, 0.5f);
                    c.haptic(h, 1.0f);
                    if (s.hp <= 0) killBurst(s, c, hd.vel * 0.6f, "punched");
                    else { s.vel = hd.vel * 0.6f; s.airborne = true; s.state = S_THROWN; s.fleeT = 6; }
                }
            }
        }
        // held survivors follow their hand
        for (int h = 0; h < 2; ++h) if (held_[h] >= 0) {
            Surv& s = sv_[held_[h]];
            const vec3 anchor = (held_[1 - h] == s.id) ? (c.hands[0].pos + c.hands[1].pos) * 0.5f : c.hands[h].pos;
            s.fig.pos = anchor + vec3(0, -0.12f, 0);
            s.nav.pos = s.fig.pos - vec3(0, 0.62f, 0);
            s.fig.yaw = yawOf(flatDir(s.fig.pos, c.head));
            s.fig.pitch = -0.4f;
            s.fig.useHands = false;
            s.scream -= c.dt;
            if (s.scream <= 0) { s.scream = 0.8f; c.sfx(SND_SCREAM_A, s.fig.pos, 0.7f, 0.9f + 0.3f * rng_.f()); }
            s.hp -= c.dt * 2.0f;   // crushed
            if (s.hp <= 0) killBurst(s, c, vec3(0), "crushed");
        }
        // pulling a part away
        if (part_ != P_NONE && partOwner_ >= 0 && sv_[partOwner_].alive) {
            Surv& s = sv_[partOwner_];
            const int other = 1 - partHand_;
            if (held_[other] == s.id && held_[partHand_] == s.id) {
                const float sep = glm::length(c.hands[0].pos - c.hands[1].pos);
                if (sep - sep0_ > 0.4f) tear(s, c, partHand_, other);
            } else part_ = P_NONE;
        }
    }

    void tear(Surv& s, ModeCtx& c, int pullHand, int holdHand) {
        const vec3 pv = c.hands[pullHand].vel, hv = c.hands[holdHand].vel;
        const vec3 at = c.hands[pullHand].pos;
        c.sfx(SND_RIP, at, 1.0f);
        c.sfx(SND_SQUELCH, at, 1.0f);
        c.sfx(SND_BONE, at, 0.9f);
        c.haptic(-1, 1.0f);
        shake_ = std::max(shake_, 0.7f);
        c.gore->blood(at, glm::normalize(pv + vec3(0, 0.5f, 0)), 70, 5.0f, 0.8f);
        const ApeLook L = s.fig.look;
        if (part_ == P_HEAD) {
            c.gore->gib(G_HEAD, apeHeadPos(s.fig), pv * 0.8f, L, s.fig.scale, 4.0f);
            s.fig.hasHead = false;
            const int parts = (s.fig.hasArm[0] ? PART_ARM_L : 0) | (s.fig.hasArm[1] ? PART_ARM_R : 0);
            c.gore->gib(G_TORSO_TOP, s.fig.pos, hv * 0.5f + vec3(0, 1.5f, 0), L, s.fig.scale, 4.0f, glm::quat(1, 0, 0, 0), parts);
            c.gore->gib(G_TORSO_LOW, apeWaist(s.fig), hv * 0.4f, L, s.fig.scale, 3.0f);
            c.gore->pool(s.fig.pos, 1.2f);
            s.alive = false;
            finalKill(s, c);
        } else if (part_ == P_ARM_L || part_ == P_ARM_R) {
            const int side = part_ == P_ARM_L ? 0 : 1;
            c.gore->gib(G_ARM, apeShoulder(s.fig, side), pv * 0.8f, L, s.fig.scale, 3.5f);
            s.fig.hasArm[side] = false;
            s.hp -= 45;
            s.bleed = 12;
            if (s.hp <= 0) { s.alive = false; c.gore->gib(G_TORSO_TOP, s.fig.pos, hv * 0.4f, L, s.fig.scale, 3.0f); finalKill(s, c); }
            else {
                // the survivor drops free, screaming, to bleed and run
                held_[0] = held_[1] = -1;
                s.state = S_THROWN; s.vel = hv * 0.3f; s.airborne = true; s.fleeT = 10;
            }
        } else {   // rip in half
            const int parts = (s.fig.hasHead ? PART_HEAD : 0) | (s.fig.hasArm[0] ? PART_ARM_L : 0) | (s.fig.hasArm[1] ? PART_ARM_R : 0);
            c.gore->gib(G_TORSO_TOP, s.fig.pos, hv * 0.8f + vec3(0, 1.5f, 0), L, s.fig.scale, 4.0f, glm::quat(1, 0, 0, 0), parts);
            c.gore->gib(G_TORSO_LOW, apeWaist(s.fig), pv * 0.8f, L, s.fig.scale, 4.0f);
            for (int i = 0; i < 5; ++i) c.gore->gib(i % 2 ? G_CHUNK : G_BONE, apeWaist(s.fig), rng_.unit() * 3.0f + vec3(0, 2, 0), L, s.fig.scale * 0.8f, 1.5f);
            c.gore->pool(s.fig.pos, 1.8f);
            s.alive = false;
            finalKill(s, c);
        }
        part_ = P_NONE;
    }

    void finalKill(Surv& s, ModeCtx& c) {
        for (int h = 0; h < 2; ++h) if (held_[h] == s.id) held_[h] = -1;
        ++kills_;
        c.prog->quest(Q_KILL_SURVIVORS);
        c.prog->stat(Progress::S_KILLS);
        c.sfx(SND_SCREAM_B, s.fig.pos, 0.8f);
        c.sfx(SND_GURGLE, s.fig.pos, 0.8f);
    }

    void aiSurvivor(Surv& s, ModeCtx& c) {
        if (!s.alive) return;
        const float dt = c.dt;
        const float dist = xzDist(s.fig.pos, c.head);
        const bool sees = dist < 14.0f && canSee(c.world, s.fig.pos + vec3(0, 0.4f, 0), c.head);
        if (s.state == S_HELD) return;
        if (s.state == S_THROWN) {
            // ballistic flight: smash into the wall = splat
            vec3 d = s.vel * dt;
            const float len = glm::length(d);
            CastHit h;
            const float spd = glm::length(s.vel);
            s.vel.y -= 9.8f * dt;
            if (len > 1e-5f && c.world && c.world->sphereCast(s.fig.pos, 0.3f, d / len, len, h)) {
                if (spd > 6.0f) {
                    c.gore->splat(h.point, h.normal, 1.3f);
                    c.gore->splat(h.point + h.normal * 0.1f + vec3(0, 0.4f, 0), h.normal, 0.8f);
                    killBurst(s, c, s.vel * 0.25f + h.normal * 2.0f, "splat");
                    c.sfx(SND_THUD, h.point, 1.0f);
                    return;
                }
                s.hp -= 15;
                s.vel = glm::reflect(s.vel, h.normal) * 0.3f;
                if (h.normal.y > 0.6f) { s.state = S_DOWN; s.down = 1.5f; s.airborne = false; s.vel = vec3(0); s.nav.pos = s.fig.pos - vec3(0, 0.62f, 0); c.sfx(SND_THUD, h.point, 0.7f); }
            } else {
                s.fig.pos += d;
            }
            s.nav.pos = s.fig.pos - vec3(0, 0.62f, 0);
            s.fig.pitch += dt * 6.0f;
            if (s.hp <= 0) killBurst(s, c, s.vel * 0.3f, "dead");
            // landed on the floor
            if (c.world) {
                CastHit f;
                if (s.vel.y < 0 && c.world->sphereCast(s.fig.pos, 0.2f, {0, -1, 0}, 0.5f, f)) {
                    s.state = S_DOWN; s.down = 1.2f; s.airborne = false; s.vel = vec3(0); s.fig.pitch = 0;
                    s.nav.pos = f.point; s.fig.pos = s.nav.pos + vec3(0, 0.62f, 0);
                    s.hp -= std::min(30.0f, spd * 3.0f);
                    c.sfx(SND_THUD, f.point, 0.8f);
                    if (s.hp <= 0) killBurst(s, c, vec3(0, 1, 0), "fell");
                }
            }
            return;
        }
        if (s.state == S_DOWN) {
            s.down -= dt;
            s.fig.pitch = 0;
            if (s.down <= 0) { s.state = S_FLEE; s.fleeT = 8; }
            return;
        }
        s.stun = std::max(0.0f, s.stun - dt);
        if (s.stun > 0) return;
        if (sees && dist < (s.state == S_HIDE ? 5.0f : 10.0f)) {
            if (s.state != S_FLEE) { c.sfx(SND_SCREAM_A, s.fig.pos, 0.9f); }
            s.state = S_FLEE;
            s.fleeT = 6.0f;
        }
        if (s.state == S_HIDE) {
            s.wander -= dt;
            s.fig.useHands = false;
            s.fig.lookAt = c.head;
            if (s.wander <= 0) { s.state = S_WANDER; s.wander = rng_.range(8, 16); s.spot = info_.hideSpots[rng_.i((int)info_.hideSpots.size())]; }
            return;
        }
        if (s.state == S_WANDER) {
            s.walk(nav_, c.world, s.spot, 2.0f, dt, 0);
            if (s.arrived(s.spot, 0.6f)) { s.state = S_HIDE; s.wander = rng_.range(8, 16); }
            return;
        }
        // flee: run for the hiding spot farthest from you
        s.fleeT -= dt;
        s.fleeRepick -= dt;
        if (s.fleeRepick <= 0 || s.arrived(s.spot, 0.7f)) {
            s.fleeRepick = 2.5f;
            float best = -1;
            for (int k = 0; k < 4; ++k) {
                const vec3 cand = info_.hideSpots[rng_.i((int)info_.hideSpots.size())];
                const float sc = xzDist(cand, c.head) - 0.3f * xzDist(cand, s.fig.pos);
                if (sc > best) { best = sc; s.spot = cand; }
            }
        }
        s.walk(nav_, c.world, s.spot, 4.2f, dt, 0);
        if (s.fleeT <= 0 && !sees) { s.state = S_HIDE; s.wander = rng_.range(6, 12); }
    }

    WarehouseInfo info_;
    NavGraph nav_;
    CollisionWorld cw_;
    bool built_ = false;
    std::vector<Surv> sv_;
    int kills_ = 0;
    float pingT_ = 2, sonarT_ = 0, banner_ = 0;
    int held_[2] = {-1, -1};
    bool prevGrip_[2] = {false, false};
    float punchCd_[2] = {0, 0};
    int part_ = P_NONE, partHand_ = 0, partOwner_ = -1;
    float sep0_ = 0;
    HandIn cl_[2];
    vec3 head_{0}, fwd_{0, 0, -1};
    int skin_ = 0;
    Rng rng_{5};
    bool first_ = true, sent_ = false;
};
}  // namespace

std::unique_ptr<Mode> makeMonsterMode() { return std::make_unique<MonsterMode>(); }

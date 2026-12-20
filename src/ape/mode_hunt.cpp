#include <cstdio>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/monsters.h"
#include "ape/warehouse.h"

using glm::vec3;

// Hunt: you are a survivor. Three generators have to be cranked by hand (circle the handle) to open the exit shutter while the Ripper
// hunts by sound: cranking, running and heavy footsteps carry. Get out alive.
namespace {
constexpr float kCrankTurns = 9.0f;   // full circles per generator

class HuntMode : public Mode {
public:
    const char* name() const override { return "Hunt"; }
    int zone() const override { return Z_WAREHOUSE; }
    int door() const override { return D_HUNT; }
    int musicId() const override { return chase_ > 0 ? MUS_CHASE : MUS_HUNT; }
    void buildMap() override { buildWarehouse(map_, info_); }

    void begin(ModeCtx& c) override {
        startRun(c);
        sent_ = false;
        if (!built_) {
            built_ = true;
            cw_.setMesh(map_.colPos, map_.colIdx);
            buildGridNav(nav_, cw_, info_.lo, info_.hi, 2.0f, 0.0f);
            nav_.autoLink(cw_, 3.2f, 0.22f, 0.7f);
        }
        for (int i = 0; i < 3; ++i) { prog_[i] = 0; running_[i] = false; }
        crankHand_ = -1;
        lastAng_ = 0;
        open_ = 0;
        h_.place(info_.monsterStart, 0);
        h_.fig.scale = 1.0f;
        state_ = PATROL;
        target_ = info_.monsterStart;
        stun_ = 0;
        chase_ = 0;
        lastSeen_ = vec3(0);
        stride_ = 0;
        noise_ = 0;
        investigate_ = false;
        rng_ = Rng(c.rng ? c.rng->next() : 9u);
        c.teleport(info_.playerStart);
        c.items->clear();
        c.gore->clear();
        banner_ = 5.0f;
        spawnGrace_ = 8.0f;
        prevHead_ = c.head;
    }

    bool takeCollision(std::vector<vec3>& p, std::vector<uint32_t>& i) override {
        if (sent_ && !openSent_) return false;
        if (sent_ && openSent_) { p.clear(); i.clear(); openSent_ = false; return true; }
        sent_ = true;
        warehouseShutterCollision(info_, p, i);
        return true;
    }

    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) { if (phase_ == P_DYING && !won_) h_.fig.mouth = 1; return; }
        banner_ = std::max(0.0f, banner_ - c.dt);
        spawnGrace_ = std::max(0.0f, spawnGrace_ - c.dt);
        cranking(c);
        // noise: running, cranking
        const float speed = glm::length(flat(c.head - prevHead_)) / std::max(c.dt, 1e-4f);
        prevHead_ = c.head;
        noise_ = std::max(0.0f, noise_ - c.dt * 6.0f);
        noise_ = std::max(noise_, speed > 2.5f ? 3.0f + speed * 1.6f : 0.0f);
        if (crankHand_ >= 0) noise_ = std::max(noise_, 17.0f);
        hunter(c);
        int done = 0;
        for (int i = 0; i < 3; ++i) done += running_[i];
        const bool exitOpen = done == 3;
        if (exitOpen) {
            if (open_ <= 0.0f) { c.sfxUi(SND_ALARM, 0.8f); openSent_ = true; sent_ = true; banner_ = 3.0f; bannerText_ = "THE EXIT IS OPEN"; }
            open_ = std::min(1.0f, open_ + c.dt * 0.4f);
            if (xzDist(c.head, info_.exitDoor) < 3.2f || c.head.z < info_.exitDoor.z - 0.2f) {
                report_.won = true;
                report_.title = "YOU ESCAPED";
                report_.xp = 120;
                report_.scraps = 60;
                report_.research = 8;
                char b[48];
                std::snprintf(b, sizeof b, "TIME %d:%02d", (int)t_ / 60, (int)t_ % 60);
                report_.lines = {b, "ALL GENERATORS RUNNING"};
                c.prog->quest(Q_SURVIVE_HUNT);
                c.prog->stat(Progress::S_HUNTS);
                finish(c, true);
            }
        }
    }

    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        warehouseShutter(b, info_, open_);
        for (int i = 0; i < 3; ++i) {
            const vec3 g = info_.generators[i];
            // the crank: a wheel on a stub, spinning with the progress
            const vec3 hub = g + vec3(0, 1.25f, 0.7f);
            b.capsule(g + vec3(0, 1.25f, 0.45f), hub, 0.05f, DC_METAL_DK, 6);
            const float a = prog_[i] * kCrankTurns * 6.2832f;
            const vec3 handle = hub + vec3(std::cos(a) * 0.26f, std::sin(a) * 0.26f, 0);
            b.capsule(hub, handle, 0.025f, DC_METAL, 5);
            b.capsule(handle, handle + vec3(0, 0, 0.12f), 0.035f, DC_RED, 6);
            // a progress bar above it
            b.box(g + vec3(0, 2.2f, 0.52f), {0.55f, 0.06f, 0.02f}, 0, DC_BLACK);
            b.box(g + vec3(-0.55f + 0.55f * prog_[i], 2.2f, 0.54f), {0.55f * prog_[i] + 0.001f, 0.045f, 0.015f}, 0, running_[i] ? DC_GREEN : DC_ORANGE, true);
            if (running_[i]) b.box(g + vec3(0, 1.25f, 0), {0.6f, 0.08f, 0.35f}, 0, DC_GREEN, true);
        }
        drawMonster(b, M_RIPPER, h_.nav.pos, h_.fig.yaw, time, state_ == CHASE ? 1.0f : 0.1f, stride_);
        if (state_ == INVESTIGATE || state_ == CHASE) b.box(h_.nav.pos + vec3(0, 2.2f, 0), {0.05f, 0.05f, 0.05f}, 0, state_ == CHASE ? DC_RED : DC_YELLOW, true);
        if (phase_ == P_DYING && !won_) drawJumpscare(b, M_RIPPER, eye, fwd_, deathCamT());
        if (banner_ > 0 && phase_ == P_PLAY) {
            const std::string t = bannerText_.empty() ? "SURVIVE" : bannerText_;
            drawBanner(b, eye, fwd_, t, banner_ > 3 || bannerText_.empty() ? "CRANK THE THREE GENERATORS" : "", DC_ORANGE, std::min(1.0f, banner_));
        }
    }

    std::vector<std::string> hud(const vec3&) const override {
        std::vector<std::string> l = {"HUNT"};
        char b[64];
        for (int i = 0; i < 3; ++i) {
            std::snprintf(b, sizeof b, "GEN %d  %s", i + 1, running_[i] ? "ON" : (std::to_string((int)(prog_[i] * 100)) + "%").c_str());
            l.push_back(b);
        }
        l.push_back(state_ == CHASE ? "IT SEES YOU!" : state_ == INVESTIGATE ? "IT HEARD SOMETHING" : "QUIET...");
        return l;
    }
    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        s.dark = 0.65f;
        s.clear = glm::vec4(0.004f, 0.006f, 0.012f, 1);
        applyMapLights(map_.lights, eye, time, s);
    }
    void stun(ModeCtx&, const vec3& o, const vec3& d) override {
        if (glm::dot(glm::normalize(h_.nav.pos + vec3(0, 1, 0) - o), d) > 0.93f && glm::length(h_.nav.pos - o) < 18) stun_ = 3.5f;
    }
    void onDeathCam(ModeCtx&) override {}

private:
    enum HState { PATROL, INVESTIGATE, CHASE };

    void cranking(ModeCtx& c) {
        crankHand_ = -1;
        for (int i = 0; i < 3; ++i) {
            if (running_[i]) continue;
            const vec3 hub = info_.generators[i] + vec3(0, 1.25f, 0.7f);
            for (int h = 0; h < 2; ++h) {
                const HandIn& hd = c.hands[h];
                if (!hd.gripping() || glm::length(hd.pos - hub) > 0.5f) continue;
                const float ang = std::atan2(hd.pos.y - hub.y, hd.pos.x - hub.x);
                if (crankGen_ == i && crankHandPrev_ == h) {
                    float d = ang - lastAng_;
                    while (d > 3.14159f) d -= 6.2832f;
                    while (d < -3.14159f) d += 6.2832f;
                    prog_[i] = std::clamp(prog_[i] + std::fabs(d) / 6.2832f / kCrankTurns, 0.0f, 1.0f);
                    if (std::fabs(d) > 0.01f) { crankSnd_ -= std::fabs(d); if (crankSnd_ <= 0) { crankSnd_ = 1.0f; c.sfx(SND_CRANK, hub, 0.7f, 0.9f + 0.3f * prog_[i]); c.haptic(h, 0.35f); } }
                }
                crankGen_ = i; crankHandPrev_ = h; lastAng_ = ang; crankHand_ = h;
                if (prog_[i] >= 1.0f) {
                    running_[i] = true;
                    c.sfx(SND_GEN, hub, 1.0f);
                    c.sfxUi(SND_CONFIRM, 0.8f);
                    c.haptic(-1, 0.8f);
                    // every started generator makes the hunter angry: it comes to check
                    target_ = info_.generators[i];
                    state_ = INVESTIGATE;
                }
                return;
            }
        }
        crankGen_ = -1;
    }

    void hunter(ModeCtx& c) {
        const float dt = c.dt;
        const float dist = xzDist(h_.nav.pos, c.head);
        stun_ = std::max(0.0f, stun_ - dt);
        if (spawnGrace_ > 0) return;
        if (stun_ > 0) { h_.fig.mouth = 1; return; }
        const bool sees = dist < 16.0f && canSee(c.world, h_.nav.pos + vec3(0, 1.5f, 0), c.head);
        const bool hears = noise_ > 0 && dist < noise_;
        if (sees) { if (state_ != CHASE) { c.sfx(SND_ROAR, h_.nav.pos, 1.0f); c.haptic(-1, 0.5f); } state_ = CHASE; chase_ = 5.0f; lastSeen_ = c.head; }
        else if (state_ == CHASE) { chase_ -= dt; if (chase_ <= 0) { state_ = INVESTIGATE; target_ = lastSeen_; } }
        if (hears && state_ != CHASE) { state_ = INVESTIGATE; target_ = c.head; }
        float speed = 2.2f;
        if (state_ == CHASE) { target_ = sees ? c.head : lastSeen_; speed = 4.6f + std::min(1.0f, t_ / 180.0f) * 0.6f; }
        else if (state_ == INVESTIGATE) speed = 3.3f;
        else {
            if (h_.arrived(target_, 1.0f) || rng_.chance(dt * 0.05f)) target_ = nav_.at(rng_.i((int)nav_.size()));
        }
        const vec3 before = h_.nav.pos;
        h_.walk(nav_, c.world, target_, speed, dt, 0);
        stride_ += glm::length(h_.nav.pos - before) * 0.45f;
        if (state_ == INVESTIGATE && h_.arrived(target_, 1.2f)) { state_ = PATROL; target_ = nav_.at(rng_.i((int)nav_.size())); }
        // the footsteps shake the floor
        stepT_ -= dt * speed;
        if (stepT_ <= 0) { stepT_ = 2.2f; c.sfx(SND_THUD, h_.nav.pos, 0.8f, 0.7f); }
        if (dist < 5 && std::fmod(t_, 1.0f) < dt) c.sfxUi(SND_HEARTBEAT, 0.8f);
        // caught
        if (state_ == CHASE && dist < 1.0f && std::fabs(c.head.y - (h_.nav.pos.y + 1.3f)) < 1.4f) {
            fwd_ = glm::normalize(flat(h_.nav.pos - c.head) + vec3(0, 0.001f, 0));
            report_.won = false;
            report_.title = "TORN APART";
            report_.xp = 15 + (int)((prog_[0] + prog_[1] + prog_[2]) * 20);
            report_.scraps = 5;
            report_.lines = {"THE RIPPER FOUND YOU", "GENERATORS: " + std::to_string((int)running_[0] + (int)running_[1] + (int)running_[2]) + " / 3"};
            die(c, "ripper", h_.nav.pos);
            c.sfxUi(SND_ROAR, 1.0f);
            c.gore->blood(c.head + glm::normalize(flat(h_.nav.pos - c.head)) * 0.6f, vec3(0, 0.3f, 0), 80, 4.0f, 0.9f);
        }
        fwd_ = c.fwd;
    }

    WarehouseInfo info_;
    NavGraph nav_;
    CollisionWorld cw_;
    bool built_ = false, sent_ = false, openSent_ = false;
    float prog_[3] = {0, 0, 0};
    bool running_[3] = {false, false, false};
    int crankHand_ = -1, crankGen_ = -1, crankHandPrev_ = -1;
    float lastAng_ = 0, crankSnd_ = 0, open_ = 0;
    BotApe h_;
    int state_ = PATROL;
    vec3 target_{0}, lastSeen_{0}, prevHead_{0}, fwd_{0, 0, -1};
    float stun_ = 0, chase_ = 0, stride_ = 0, noise_ = 0, banner_ = 0, spawnGrace_ = 0, stepT_ = 0;
    bool investigate_ = false;
    std::string bannerText_;
    Rng rng_{9};
};
}  // namespace

std::unique_ptr<Mode> makeHuntMode() { return std::make_unique<HuntMode>(); }

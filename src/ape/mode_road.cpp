#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/road.h"
#include "ape/truck.h"
#include "ape/ui.h"

using glm::vec3;
using glm::mat4;

// Road to Area 51. You start in a tiny walled town (the safe spot) next to a steam-engine truck with an open wagon. Buy what you need, sell
// what you find, fill the tank, then drive north: grab the wheel (grip and trigger) and turn it. Stop at houses, gas stations, farms, diners
// and facilities to loot the crates; the dead and the aliens come for you when you get close. Reach Area 51 at the end of the road.
namespace {
constexpr float kPi = 3.14159265f;
constexpr float kWheelBase = 7.0f, kMaxSteer = 0.5f, kWheelMax = 1.4f;
constexpr float kHpMax = 100.0f;

enum Panel { P_STORE = 1, P_GARAGE, P_SELL, P_PUMP, P_HELP };
enum Btn { B_MED = 1, B_AMMO, B_SHOTGUN, B_TANK, B_ENGINE, B_ARMOR, B_REPAIR, B_SELL, B_FUEL10, B_FUEL_FULL };
enum EnemyKind { E_ZOMBIE, E_RUNNER, E_ALIEN, E_BRUTE };

vec3 rotY(const vec3& v, float yaw) { const float c = std::cos(yaw), s = std::sin(yaw); return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z}; }
float wrapAngle(float a) { while (a > kPi) a -= 2 * kPi; while (a < -kPi) a += 2 * kPi; return a; }

struct Truck {
    float x = 0, z = -44.0f, yaw = 0, v = 0, wheel = 0, fuel = 15.0f, hp = 100.0f;
};
struct Enemy {
    int kind = E_ZOMBIE;
    vec3 pos{0};
    float yaw = 0, hp = 40, phase = 0, atk = 0, flash = 0, deadT = 0, shoot = 2, board = 0, seed = 0;
    bool alive = true, aggro = false, boarded = false;
    int poi = -1;
};
struct Plasma { vec3 p, v; float life; };
struct Popup { vec3 p; std::string s; float t; int color; };
struct Tracer { vec3 a, b; float life; };
struct Crew { ApeFigure fig; float cd = 1.0f, flash = 0; vec3 aim{0}; int seat = 0; };

class RoadMode : public Mode {
public:
    const char* name() const override { return "Road to Area 51"; }
    int zone() const override { return Z_ROAD; }
    int door() const override { return D_ROAD; }
    int musicId() const override { return MUS_BASE; }
    bool darkFlashlight() const override { return false; }
    void setParty(int n) override { party_ = std::clamp(n, 1, 4); }

    void buildMap() override {
        buildRoadMap(map_, info_);
        O_ = zoneOrigin(Z_ROAD);
        spawned_.assign(info_.pois.size(), false);
        opened_.assign(info_.loot.size(), false);
    }

    void begin(ModeCtx& c) override {
        startRun(c);
        if (!built_) { built_ = true; }
        rng_ = Rng(c.rng ? c.rng->next() : 99u);
        c.items->clear();
        c.gore->clear();
        truck_ = Truck();
        truck_.x = info_.truckPos.x;
        truck_.z = info_.truckPos.z;
        ui_.clear();
        enemies_.clear(); plasma_.clear(); pops_.clear(); tracers_.clear(); crew_.clear();
        std::fill(spawned_.begin(), spawned_.end(), false);
        std::fill(opened_.begin(), opened_.end(), false);
        hp_ = kHpMax; cash_ = 120; loot_ = 0; ammo_ = 36; meds_ = 0;
        tankLv_ = engLv_ = armLv_ = 0;
        kills_ = 0; meters_ = 0; kmCredited_ = 0; riding_ = false; grab_ = -1; wheelAngle0_ = 0; grabAngle0_ = 0;
        nextAmbush_ = -150.0f; fuelAccum_ = 0; musicState_ = -1; engineT_ = 0; hapT_ = 0; panelT_ = 0; townHealT_ = 0;
        reload_[0] = reload_[1] = 0; cd_[0] = cd_[1] = 0; prevTrig_[0] = prevTrig_[1] = false; prevSq_[0] = prevSq_[1] = false;
        banner_ = 5.0f; bannerLine_ = "DUSTY GAP"; bannerSub_ = "FILL THE TANK. DRIVE NORTH. REACH AREA 51.";
        // the crew: friendly apes that ride the wagon and shoot what comes close
        for (int i = 1; i < party_; ++i) {
            Crew cr;
            cr.fig.look = botLook(i + 2);
            cr.fig.scale = 0.9f;
            cr.seat = i - 1;
            crew_.push_back(cr);
        }
        rebuildTruck(true);
        // you start on the ground behind the wagon; the pistol waits on the console shelf
        const vec3 start = truckWorld(vec3(0, 0, 12.0f));
        c.teleport(start);
        pistol_ = c.items->spawn(I_PISTOL, truckWorld(vec3(0.0f, 1.15f, 5.5f)) + vec3(0, 0.1f, 0));
        for (int i = 0; i < 6; ++i) c.items->spawn(I_BOTTLE, truckWorld(vec3(-1.0f + 0.2f * i, 1.1f, 8.5f)) + vec3(0, 0.1f, 0));
        if (const char* z = std::getenv("OODIE_ROAD_Z")) {   // screenshots: start further up the road
            truck_.z = (float)std::atof(z); truck_.x = roadCenterX(truck_.z); rebuildTruck(true);
            c.teleport(truckWorld(vec3(0, 0, 12.0f)));
        }
        refreshPanels(c);
    }

    // ----------------------------------------------------------------------------------------------------------------------
    void update(ModeCtx& c) override {
        tickBase(c);
        if (phase_ != P_PLAY) return;
        const float dt = c.dt;
        fwd_ = c.fwd;
        banner_ = std::max(0.0f, banner_ - dt);
        panelT_ -= dt;
        if (panelT_ <= 0) { panelT_ = 0.2f; refreshPanels(c); }
        ui_.update(dt, c.head, c.hands, ev_);
        for (const UiClick& k : ui_.takeClicks()) click(k.button, c);
        edges(c);
        drive(c);
        if (c.head.y < O_.y - 4.0f) c.teleport(truckWorld(vec3(0, 1.05f, 6.0f)));
        spawnEnemies(c);
        enemies(c);
        plasmas(c);
        crew(c);
        guns(c);
        melee(c);
        lootCrates(c);
        townLife(c);
        for (Popup& p : pops_) { p.t -= dt; p.p.y += dt * 0.5f; }
        pops_.erase(std::remove_if(pops_.begin(), pops_.end(), [](const Popup& p) { return p.t <= 0; }), pops_.end());
        for (Tracer& t : tracers_) t.life -= dt;
        tracers_.erase(std::remove_if(tracers_.begin(), tracers_.end(), [](const Tracer& t) { return t.life <= 0; }), tracers_.end());
        if (phase_ != P_PLAY) return;
        // the end of the road
        if (local(c.head).z < info_.areaZ + 14.0f && local(c.head).y > -2.0f) win(c);
        // music follows the danger
        int want = inTown(info_, local(c.head).x, local(c.head).z) ? 0 : 1;
        for (const Enemy& e : enemies_) if (e.alive && e.aggro && glm::length(e.pos - c.head) < 40.0f) want = 2;
        if (want != musicState_) { musicState_ = want; c.music(want == 0 ? MUS_BASE : want == 1 ? MUS_HUNT : MUS_CHASE); }
    }

    bool takeCollision(std::vector<vec3>& pos, std::vector<uint32_t>& idx) override {
        if (!colDirty_) return false;
        colDirty_ = false;
        pos = truckColPos_;
        idx = truckColIdx_;
        return true;
    }

    float debugGet(const char* what) const override {
        const std::string w = what;
        if (w == "fuel") return truck_.fuel;
        if (w == "x") return truck_.x;
        if (w == "z") return truck_.z;
        if (w == "yaw") return truck_.yaw;
        if (w == "v") return truck_.v;
        if (w == "hp") return hp_;
        if (w == "kills") return (float)kills_;
        if (w == "cash") return (float)cash_;
        return 0.0f;
    }
    void debugSet(const char* what, float v) override {
        const std::string w = what;
        if (w == "fuel") truck_.fuel = v;
        else if (w == "cash") cash_ = (int)v;
        else if (w == "loot") loot_ = (int)v;
        else if (w == "hp") hp_ = v;
        else if (w == "truckz") { truck_.z = v; rebuildTruck(true); }
        else if (w == "nextambush") nextAmbush_ = v;
    }

    // ----------------------------------------------------------------------------------------------------------------------
    void draw(DecorBuilder& b, const vec3& eye, float time) const override {
        b.append(truckMesh_);
        // the wheel
        {
            const mat4 M = truckM();
            const vec3 w = vec3(M * glm::vec4(truckWheelLocal(), 1.0f));
            const mat4 W = M * glm::translate(glm::mat4(1.0f), truckWheelLocal());
            DecorMesh tmp;
            DecorBuilder wb(&tmp);
            wb.setTransform(W);
            drawWheel(wb, vec3(0), truck_.wheel, grab_ >= 0);
            b.append(tmp);
            (void)w;
            // the dashboard: fuel and speed bars on the console face
            DecorMesh dash;
            DecorBuilder db(&dash);
            db.setTransform(M * glm::translate(glm::mat4(1.0f), vec3(0, 0, kTruckOriginZ * -1.0f + (kTruckOriginZ)) ) );
            const float fuel = std::clamp(truck_.fuel / tankMax(), 0.0f, 1.0f), spd = std::clamp(std::fabs(truck_.v) / maxSpeed(), 0.0f, 1.0f);
            // local to the truck frame: the console face is at z ~ 0.33, y 2.2
            db.setTransform(M);
            db.box({-0.25f, 2.22f, 0.342f}, {0.14f * fuel, 0.045f, 0.004f}, 0, fuel < 0.2f ? DC_RED : DC_GREEN, true);
            db.box({0.25f, 2.22f, 0.342f}, {0.14f * spd, 0.045f, 0.004f}, 0, DC_AMBER, true);
            db.textCentered("FUEL", {-0.25f, 2.34f, 0.343f}, {1, 0, 0}, {0, 1, 0}, 0.012f, DC_WHITE, true);
            db.textCentered("SPEED", {0.25f, 2.34f, 0.343f}, {1, 0, 0}, {0, 1, 0}, 0.012f, DC_WHITE, true);
            b.append(dash);
        }
        // loot markers on unopened crates nearby
        for (size_t i = 0; i < info_.loot.size(); ++i) {
            if (opened_[i]) continue;
            const vec3 p = O_ + info_.loot[i].pos;
            if (glm::length(p - eye) > 45.0f) continue;
            const float bob = std::sin(time * 3.0f + i) * 0.06f;
            b.gem(glm::translate(glm::mat4(1.0f), p + vec3(0, 0.45f + bob, 0)) * glm::rotate(glm::mat4(1.0f), time * 1.5f, vec3(0, 1, 0)), 0.1f, info_.loot[i].tier >= 2 ? DC_SLIME : DC_GOLD, true);
        }
        // the dead and the aliens
        for (const Enemy& e : enemies_) if (glm::length(e.pos - eye) < 130.0f) drawEnemy(b, e, time);
        for (const Plasma& p : plasma_) { b.ellipsoid(p.p, vec3(0.16f), DC_SLIME, 0, true, 4, 6); b.ellipsoid(p.p, vec3(0.3f), DC_MINT, 0, true, 4, 6); }
        for (const Tracer& t : tracers_) b.capsule(t.a, t.b, 0.006f, DC_YELLOW, 3, true);
        // the crew
        for (const Crew& cr : crew_) {
            drawApe(b, cr.fig, eye);
            if (cr.flash > 0) b.box(cr.fig.pos + glm::normalize(cr.aim - cr.fig.pos) * 0.5f, vec3(0.07f), 0, DC_YELLOW, true);
        }
        // the searchlights of Area 51
        for (int i = 0; i < 4; ++i) {
            const vec3 base = O_ + vec3(i < 2 ? -40.0f : 40.0f, 16.5f, info_.areaZ + 6.0f);
            if (glm::length(base - eye) > 200.0f) continue;
            const float a = time * 0.5f + i * 1.7f;
            const vec3 dir = glm::normalize(vec3(std::sin(a) * 0.5f, 1.0f, std::cos(a * 0.7f) * 0.5f - 0.4f));
            b.capsule(base, base + dir * 70.0f, 0.5f, DC_MINT, 6, true);
        }
        for (const Popup& p : pops_) {
            const vec3 f = flatDir(p.p, eye);
            const vec3 r = glm::normalize(glm::cross(vec3(0, 1, 0), f));
            b.textCentered(p.s, p.p, -r, vec3(0, 1, 0), 0.012f, p.color, true);
        }
        ui_.draw(b, eye, time);
        if (banner_ > 0 && phase_ == P_PLAY) drawBanner(b, eye, fwd_, bannerLine_, bannerSub_, DC_ORANGE, std::min(1.0f, banner_));
        if (phase_ == P_DYING && !won_) drawBanner(b, eye, fwd_, "YOU DIDN'T MAKE IT", "", DC_RED, 1.0f);
        if (phase_ == P_DYING && won_) drawBanner(b, eye, fwd_, "AREA 51", "YOU MADE IT", DC_SLIME, 1.0f);
    }

    std::vector<std::string> hud(const vec3&) const override {
        char s[80];
        std::vector<std::string> l = {"ROAD TO AREA 51"};
        std::snprintf(s, sizeof s, "HP %d  CASH $%d", (int)std::max(0.0f, hp_), cash_);
        l.push_back(s);
        std::snprintf(s, sizeof s, "FUEL %d%%  %d KMH", (int)std::lround(100.0f * truck_.fuel / tankMax()), (int)std::lround(std::fabs(truck_.v) * 3.6f));
        l.push_back(s);
        std::snprintf(s, sizeof s, "LOOT $%d  AMMO %d", loot_, ammo_);
        l.push_back(s);
        std::snprintf(s, sizeof s, "AREA 51 IN %.1f KM", std::max(0.0f, (truck_.z - info_.areaZ) / 1000.0f));
        l.push_back(s);
        return l;
    }

    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        const float p = std::clamp(-local(eye).z / 2400.0f, 0.0f, 1.0f);
        // bright morning in town, orange dusk around the middle, a dark night near Area 51
        const glm::vec3 day(0.66f, 0.76f, 0.86f), dusk(0.82f, 0.45f, 0.28f), night(0.015f, 0.02f, 0.05f);
        glm::vec3 sky;
        float dark;
        if (p < 0.4f) { const float t = smooth01(p / 0.4f); sky = glm::mix(day, dusk, t); dark = 0.03f * t; }
        else { const float t = smooth01((p - 0.4f) / 0.4f); sky = glm::mix(dusk, night, t); dark = 0.03f + 0.17f * t; }
        s.clear = glm::vec4(sky, 1);
        s.dark = dark;
        const float night01 = smooth01((p - 0.3f) / 0.4f);
        // the engine's headlights
        const mat4 M = truckM();
        const vec3 head = vec3(M * glm::vec4(0, 2.1f, -9.4f, 1.0f)), dir = glm::normalize(vec3(M * glm::vec4(0, -0.05f, -1.0f, 0.0f)));
        LightSetup h1;
        h1.posRadius = glm::vec4(head, 55.0f);
        h1.colorIntensity = glm::vec4(1.0f, 0.92f, 0.7f, 0.5f + 1.6f * night01);
        h1.cone = glm::vec4(dir, 0.86f);
        s.lights[0] = h1;
        LightSetup h2 = h1;
        h2.posRadius = glm::vec4(head + dir * 2.0f - vec3(0, 0.8f, 0), 18.0f);
        h2.cone = glm::vec4(dir, 0.6f);
        h2.colorIntensity.w = 0.4f + 0.8f * night01;
        s.lights[1] = h2;
        applyMapLights(map_.lights, eye, time, s, 2);
    }

    std::vector<vec3> debugActors() const override {
        std::vector<vec3> v;
        for (const Enemy& e : enemies_) if (e.alive) v.push_back(e.pos);
        return v;
    }

private:
    // ---- frames ----
    mat4 truckM() const { return glm::translate(glm::mat4(1.0f), O_ + vec3(truck_.x, 0, truck_.z)) * glm::rotate(glm::mat4(1.0f), truck_.yaw, vec3(0, 1, 0)); }
    vec3 truckWorld(const vec3& l) const { return vec3(truckM() * glm::vec4(l, 1.0f)); }
    vec3 local(const vec3& w) const { return w - O_; }
    vec3 heading() const { return {-std::sin(truck_.yaw), 0, -std::cos(truck_.yaw)}; }
    float tankMax() const { return 100.0f * (1.0f + 0.3f * tankLv_); }
    float maxSpeed() const { return 19.0f * (1.0f + 0.1f * engLv_); }

    void rebuildTruck(bool force) {
        if (!force && !truckMoved_) return;
        truckMoved_ = false;
        truckMesh_ = DecorMesh();
        Geo g(&truckMesh_);
        g.b.setTransform(truckM() * glm::translate(glm::mat4(1.0f), vec3(0, 0, -kTruckOriginZ)));
        buildTrain(g, 0.0f, DC_RUST, DC_WOOD_DARK, "No.1", false);
        truckColPos_ = g.colPos();
        truckColIdx_ = g.colIdx();
        colDirty_ = true;
    }

    // ---- input edges ----
    void edges(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            sqEdge_[h] = c.hands[h].gripping() && !prevSq_[h];
            prevSq_[h] = c.hands[h].gripping();
            trigEdge_[h] = c.hands[h].shooting() && !prevTrig_[h];
            prevTrig_[h] = c.hands[h].shooting();
        }
    }

    // ---- driving ----
    bool onTruck(const vec3& worldPos) const {
        const vec3 l = vec3(glm::inverse(truckM()) * glm::vec4(worldPos, 1.0f));
        return std::fabs(l.x) < 2.3f && l.z > -1.0f && l.z < 9.8f && l.y > 0.4f && l.y < 7.0f;
    }

    void drive(ModeCtx& c) {
        const float dt = c.dt;
        const mat4 Mold = truckM();
        const bool wasRiding = riding_;
        riding_ = onTruck(c.head);
        // the wheel: hold trigger and grip on it, then turn
        const vec3 wc = truckWorld(truckWheelLocal());
        const mat4 inv = glm::inverse(Mold);
        if (grab_ >= 0) {
            const HandIn& hd = c.hands[grab_];
            if (!(hd.gripping() && hd.shooting()) || glm::length(hd.pos - wc) > 0.9f) { grab_ = -1; }
        }
        if (grab_ < 0) {
            for (int h = 0; h < 2; ++h) {
                const HandIn& hd = c.hands[h];
                if (hd.gripping() && hd.shooting() && glm::length(hd.pos - wc) < 0.5f) {
                    grab_ = h;
                    const vec3 l = vec3(inv * glm::vec4(hd.pos, 1.0f)) - truckWheelLocal();
                    grabAngle0_ = std::atan2(l.y, l.x);
                    wheelAngle0_ = truck_.wheel;
                    c.sfx(SND_CLICK, wc, 0.5f);
                    break;
                }
            }
        }
        bool gas = false;
        if (grab_ >= 0) {
            const vec3 l = vec3(inv * glm::vec4(c.hands[grab_].pos, 1.0f)) - truckWheelLocal();
            const float a = std::atan2(l.y, l.x);
            truck_.wheel = std::clamp(wheelAngle0_ + wrapAngle(a - grabAngle0_), -kWheelMax, kWheelMax);
            gas = true;
            c.haptic(grab_, 0.05f + 0.1f * std::fabs(truck_.v) / maxSpeed());
        } else {
            truck_.wheel = approach(truck_.wheel, 0.0f, dt * 1.6f);
        }
        // the other hand: grip brakes, trigger reverses
        bool brake = false, reverse = false;
        for (int h = 0; h < 2; ++h) {
            if (h == grab_) continue;
            if (c.hands[h].gripping() && !c.hands[h].shooting() && glm::length(c.hands[h].pos - wc) > 0.6f) brake = true;
            if (c.hands[h].shooting() && !c.hands[h].gripping() && glm::length(c.hands[h].pos - wc) > 0.6f && grab_ < 0) reverse = riding_;
        }
        if (grab_ < 0) brake = brake && riding_;
        const bool inT = inTown(info_, truck_.x, truck_.z);
        const bool off = !inT && std::fabs(truck_.x - roadCenterX(truck_.z)) > info_.roadHalf + 1.5f;
        float vmax = maxSpeed() * (off ? 0.55f : 1.0f);
        if (inT) vmax = 8.0f;
        const bool canRun = truck_.fuel > 0 && truck_.hp > 0;
        float acc = 0;
        if (gas && canRun) acc = 6.0f * (1.0f + 0.1f * engLv_) * (1.0f - std::max(0.0f, truck_.v) / (vmax + 0.1f));
        else if (reverse && canRun && !gas) acc = -4.0f;
        float v = truck_.v + acc * dt;
        if (brake) v = approach(v, 0.0f, 14.0f * dt);
        else if (acc == 0) v = approach(v, 0.0f, (1.6f + (off ? 4.0f : 0.0f) + 0.012f * v * v) * dt);
        if (v > vmax) v = approach(v, vmax, 9.0f * dt);
        v = std::max(v, -5.0f);
        truck_.v = v;
        const float steerAng = kMaxSteer * (truck_.wheel / kWheelMax) / (1.0f + 0.045f * std::fabs(v));
        truck_.yaw += (v / kWheelBase) * std::tan(steerAng) * dt * 1.6f;
        const vec3 hd = heading();
        float nx = truck_.x + hd.x * v * dt, nz = truck_.z + hd.z * v * dt;
        // props and buildings: bounce off them
        const float cz[5] = {-7.5f, -3.5f, 0.5f, 4.5f, 8.5f};
        for (int pass = 0; pass < 2; ++pass)
            for (int k = 0; k < 5; ++k) {
                const vec3 cc = vec3(nx, 0, nz) + rotY({0, 0, cz[k]}, truck_.yaw);
                for (const RoadDisc& d : info_.obstacles) {
                    const float dx = cc.x - d.x, dz = cc.z - d.z, rr = d.r + 1.9f, dd = std::hypot(dx, dz);
                    if (dd < rr && dd > 1e-3f) {
                        const float push = rr - dd;
                        nx += dx / dd * push; nz += dz / dd * push;
                        if (std::fabs(truck_.v) > 2.5f) {
                            truck_.hp = std::max(0.0f, truck_.hp - std::fabs(truck_.v) * 1.2f);
                            c.sfx(SND_CLANG, truckWorld({0, 1, cz[k]}), 1.0f);
                            c.haptic(-1, 0.6f);
                            shake_ = std::max(shake_, 0.5f);
                            if (truck_.hp <= 0) pop(truckWorld({0, 3, 0}), "ENGINE DEAD", DC_RED);
                        }
                        truck_.v *= -0.2f;
                    }
                }
            }
        nx = std::clamp(nx, info_.townMinX - 50.0f, 88.0f);
        const float dz = nz - truck_.z;
        truck_.x = nx;
        truck_.z = nz;
        // fuel and distance
        const float moved = std::fabs(v) * dt;
        if (gas && canRun) truck_.fuel = std::max(0.0f, truck_.fuel - moved / 22.0f - dt * 0.02f);
        else truck_.fuel = std::max(0.0f, truck_.fuel - moved / 60.0f);
        if (moved > 0 && dz < 0) {
            meters_ += -dz;
            while (meters_ - kmCredited_ >= 1000.0f) { kmCredited_ += 1000.0f; c.prog->quest(Q_ROAD_KM); pop(c.head + vec3(0, 0.6f, 0), "1 KM", DC_YELLOW); }
        }
        if (truck_.fuel <= 0 && !outOfFuel_) { outOfFuel_ = true; pop(truckWorld({0, 3, 0}), "OUT OF FUEL", DC_RED); c.sfxUi(SND_BUZZ, 0.8f); }
        if (truck_.fuel > 0) outOfFuel_ = false;
        engineT_ -= dt;
        if (std::fabs(v) > 0.4f && engineT_ <= 0) { engineT_ = 0.55f; c.sfx(SND_GEN, truckWorld({0, 1, -6}), 0.25f, 0.6f + 0.03f * std::fabs(v)); }
        if (std::fabs(v) > 0.01f || grab_ >= 0 || std::fabs(truck_.wheel) > 0.01f) truckMoved_ = true;
        if (std::fabs(v) > 0.01f) { rebuildTruck(false); }
        // carry whoever stands on it
        const mat4 Mnew = truckM();
        if (wasRiding && riding_ && std::fabs(v) > 0.001f) {
            const vec3 l = vec3(glm::inverse(Mold) * glm::vec4(c.head, 1.0f));
            c.carry(vec3(Mnew * glm::vec4(l, 1.0f)) - c.head);
        }
        if (std::fabs(v) > 0.001f) {
            for (Item& it : c.items->items()) {
                if (it.heldBy >= 0 || it.gone || !onTruck(it.pos)) continue;
                const vec3 l = vec3(glm::inverse(Mold) * glm::vec4(it.pos, 1.0f));
                it.pos = vec3(Mnew * glm::vec4(l, 1.0f));
                it.resting = false;
            }
            // whoever clung to the wagon falls off at speed, and the dead on the road are run over
            for (Enemy& e : enemies_) {
                if (!e.alive) continue;
                if (e.boarded && std::fabs(v) > 5.0f) { e.boarded = false; e.pos = truckWorld(vec3(3.2f, 0, 4.0f)); e.pos.y = 0; hurtEnemy(c, e, 999, vec3(0, 1, 0)); continue; }
                if (e.boarded) continue;
                const vec3 el = vec3(glm::inverse(Mnew) * glm::vec4(e.pos, 1.0f));
                if (std::fabs(v) > 4.5f && std::fabs(el.x) < 1.7f && el.z > -9.3f && el.z < 9.3f && e.pos.y < 1.2f) { hurtEnemy(c, e, 999, heading() * v); c.sfx(SND_THUD, e.pos, 1.0f); cash_ += 3; }
            }
        }
        // inside the safe spot the engine can be repaired and you heal slowly
        (void)inT;
    }

    // ---- enemies ----
    void addEnemy(int kind, const vec3& pos, int poi) {
        Enemy e;
        e.kind = kind;
        e.pos = pos;
        e.poi = poi;
        e.yaw = rng_.range(0, 6.28f);
        e.phase = rng_.range(0, 6.28f);
        e.seed = rng_.f();
        e.hp = kind == E_ZOMBIE ? 40.0f : kind == E_RUNNER ? 28.0f : kind == E_ALIEN ? 60.0f : 220.0f;
        e.shoot = rng_.range(1.0f, 3.0f);
        enemies_.push_back(e);
    }
    int pickKind(float prog, bool aliens) {
        const float r = rng_.f();
        if (aliens) return (prog > 0.7f && r < 0.18f) ? E_BRUTE : (r < 0.8f ? E_ALIEN : E_ZOMBIE);
        if (prog > 0.35f && r < 0.2f) return E_ALIEN;
        return r < 0.28f ? E_RUNNER : E_ZOMBIE;
    }

    void spawnEnemies(ModeCtx& c) {
        const vec3 lh = local(c.head);
        const float prog = std::clamp(-truck_.z / 2400.0f, 0.0f, 1.0f);
        const float more = 1.0f + 0.3f * (party_ - 1);
        for (size_t i = 0; i < info_.pois.size(); ++i) {
            if (spawned_[i]) continue;
            const RoadPoi& p = info_.pois[i];
            if (std::hypot(p.pos.x - lh.x, p.pos.z - lh.z) > 140.0f) continue;
            spawned_[i] = true;
            const int n = (int)std::lround(p.guards * more);
            for (int k = 0; k < n; ++k) {
                const float a = rng_.range(0, 6.28f), r = rng_.range(5.0f, 13.0f);
                addEnemy(pickKind(prog, p.aliens), O_ + p.pos + vec3(std::cos(a) * r, 0, std::sin(a) * r), (int)i);
            }
        }
        // ambushes on the road
        if (truck_.z < nextAmbush_) {
            nextAmbush_ -= rng_.range(150.0f, 240.0f);
            const float z = truck_.z - 90.0f;
            const int n = (int)std::lround((3 + prog * 6.0f) * more);
            for (int k = 0; k < n; ++k)
                addEnemy(pickKind(prog, false), O_ + vec3(roadCenterX(z) + rng_.range(-5.0f, 5.0f), 0, z - rng_.range(0, 14.0f)), -1);
        }
        // far behind or inside the town: gone
        enemies_.erase(std::remove_if(enemies_.begin(), enemies_.end(), [&](const Enemy& e) {
            const vec3 l = local(e.pos);
            return (!e.alive && e.deadT > 9.0f) || l.z > lh.z + 260.0f || l.z < lh.z - 400.0f || (e.alive && !e.boarded && inTown(info_, l.x, l.z));
        }), enemies_.end());
    }

    void hurtPlayer(ModeCtx& c, float dmg, const vec3& from) {
        if (phase_ != P_PLAY) return;
        hp_ -= dmg * (1.0f - 0.2f * armLv_);
        hurt_ = 1.0f; shake_ = std::max(shake_, 0.4f);
        c.haptic(-1, 0.8f);
        c.sfxUi(SND_HIT, 0.8f);
        if (hp_ < 28.0f && meds_ > 0) { --meds_; hp_ = std::min(kHpMax, hp_ + 55.0f); pop(c.head + vec3(0, 0.5f, 0), "MEDKIT USED", DC_GREEN); c.sfxUi(SND_GURGLE, 0.5f); }
        if (hp_ <= 0) {
            fwd_ = glm::normalize(flat(from - c.head) + vec3(0, 0.001f, 0));
            const float km = std::max(0.0f, meters_) / 1000.0f;
            report_.won = false;
            report_.title = "YOU DIDN'T MAKE IT";
            report_.xp = 20 + (int)(km * 45) + kills_ * 2;
            report_.scraps = cash_ / 10 + (int)(km * 8);
            report_.lines = {"DISTANCE: " + fmt1(km) + " KM OF 2.4", "KILLS: " + std::to_string(kills_), "CASH LEFT: $" + std::to_string(cash_)};
            die(c, "dead", from);
        }
    }
    static std::string fmt1(float v) { char b[16]; std::snprintf(b, sizeof b, "%.1f", v); return b; }

    void hurtEnemy(ModeCtx& c, Enemy& e, float dmg, const vec3& dir) {
        if (!e.alive) return;
        e.hp -= dmg;
        e.flash = 0.18f;
        e.aggro = true;
        c.gore->blood(e.pos + vec3(0, 1.1f, 0), -glm::normalize(dir + vec3(0, 0.001f, 0)), 8, 3.0f, 0.5f);
        if (e.hp <= 0) {
            e.alive = false;
            e.deadT = 0;
            ++kills_;
            c.prog->quest(Q_ROAD_KILLS);
            c.prog->stat(Progress::S_KILLS);
            c.gore->blood(e.pos + vec3(0, 1.0f, 0), vec3(0, 1, 0), 22, 4.0f, 1.0f);
            c.gore->splat(vec3(e.pos.x, 0.01f, e.pos.z), vec3(0, 1, 0), 0.6f);
            c.sfx(SND_SPLAT, e.pos, 0.8f);
            c.sfx(e.kind >= E_ALIEN ? SND_SHRIEK : SND_GROWL, e.pos, 0.6f);
            cash_ += e.kind == E_ZOMBIE ? 4 : e.kind == E_RUNNER ? 6 : e.kind == E_ALIEN ? 12 : 40;
            if (rng_.chance(0.12f)) c.items->spawn(I_BOTTLE, e.pos + vec3(0, 0.6f, 0), vec3(0, 3, 0));
        }
    }

    void enemies(ModeCtx& c) {
        const float dt = c.dt;
        const mat4 Minv = glm::inverse(truckM());
        const float groundY = O_.y;
        for (Enemy& e : enemies_) {
            e.flash = std::max(0.0f, e.flash - dt);
            if (!e.alive) { e.deadT += dt; continue; }
            const vec3 tgt = c.head;
            vec3 to = tgt - e.pos;
            to.y = 0;
            const float d = glm::length(to);
            const float aggroR = e.kind == E_RUNNER ? 34.0f : e.kind >= E_ALIEN ? 46.0f : 26.0f;
            if (!e.aggro && d < aggroR && !inTown(info_, local(tgt).x, local(tgt).z)) e.aggro = true;
            if (e.aggro && (d > aggroR * 2.6f || inTown(info_, local(tgt).x, local(tgt).z))) e.aggro = false;
            e.atk = std::max(0.0f, e.atk - dt);
            if (!e.aggro) {   // shamble on the spot
                e.phase += dt * 1.5f;
                e.yaw += std::sin(e.phase * 0.7f + e.seed * 6.0f) * dt * 0.8f;
                continue;
            }
            const vec3 dirv = d > 1e-3f ? to / d : vec3(0, 0, 1);
            e.yaw = std::atan2(dirv.x, dirv.z);
            float speed = e.kind == E_ZOMBIE ? 1.9f : e.kind == E_RUNNER ? 4.6f : e.kind == E_ALIEN ? 3.2f : 2.6f;
            bool move = true;
            if (e.kind >= E_ALIEN) {
                // keep a firing distance and shoot bolts
                if (d < 14.0f) { speed = -speed * 0.8f; }
                else if (d < 26.0f) move = false;
                e.shoot -= dt;
                if (e.shoot <= 0 && d < 40.0f) {
                    e.shoot = rng_.range(2.0f, 3.4f) / (e.kind == E_BRUTE ? 1.4f : 1.0f);
                    const vec3 o = e.pos + vec3(0, 1.3f, 0);
                    const vec3 aim = c.head + vec3(0, -0.15f, 0) + rng_.unit() * 0.5f;
                    plasma_.push_back({o, glm::normalize(aim - o) * 15.0f, 4.0f});
                    c.sfx(SND_STUN, o, 0.7f, 1.3f);
                }
            }
            if (e.boarded) {   // on the deck: go straight for you
                const vec3 l = vec3(Minv * glm::vec4(e.pos, 1.0f));
                vec3 nl = l + vec3(Minv * glm::vec4(dirv, 0.0f)) * (speed * dt);
                nl.x = std::clamp(nl.x, -1.3f, 1.3f);
                nl.z = std::clamp(nl.z, -0.4f, 9.0f);
                e.pos = vec3(truckM() * glm::vec4(nl.x, 1.05f, nl.z, 1.0f));
            } else if (move) {
                vec3 np = e.pos + dirv * speed * dt;
                // round buildings and props
                for (const RoadDisc& dsc : info_.obstacles) {
                    const float dx = np.x - (O_.x + dsc.x), dz = np.z - (O_.z + dsc.z), rr = dsc.r + 0.35f, dd = std::hypot(dx, dz);
                    if (dd < rr && dd > 1e-3f) { np.x += dx / dd * (rr - dd); np.z += dz / dd * (rr - dd); }
                }
                // the truck is a wall to them
                const vec3 nl = vec3(Minv * glm::vec4(np, 1.0f));
                const bool nearSide = std::fabs(nl.x) < 2.7f && nl.z > -9.3f && nl.z < 9.6f;
                if (nearSide && std::fabs(nl.x) < 1.9f + 0.2f) {
                    const float sgn = nl.x >= 0 ? 1.0f : -1.0f;
                    vec3 fix = nl;
                    fix.x = sgn * 2.1f;
                    np = vec3(truckM() * glm::vec4(fix, 1.0f));
                }
                if (nearSide && std::fabs(truck_.v) < 1.5f && e.kind <= E_RUNNER && nl.z > -0.5f) {
                    e.board += dt;
                    if (e.board > 1.6f) { e.boarded = true; e.board = 0; c.sfx(SND_THUD, e.pos, 0.6f); }
                } else e.board = std::max(0.0f, e.board - dt);
                np.y = groundY;
                e.pos = np;
            }
            e.phase += dt * (e.kind == E_RUNNER ? 9.0f : 5.0f);
            // melee
            const float ey = e.boarded ? groundY + 1.05f : groundY;
            if (e.kind <= E_RUNNER || e.kind == E_BRUTE) {
                const float reach = e.kind == E_BRUTE ? 2.0f : 1.35f;
                if (d < reach && c.head.y - ey < 1.5f && e.atk <= 0) {
                    e.atk = e.kind == E_RUNNER ? 0.8f : 1.1f;
                    hurtPlayer(c, e.kind == E_RUNNER ? 7.0f : e.kind == E_BRUTE ? 22.0f : 9.0f, e.pos);
                    c.sfx(SND_SLAP, e.pos, 0.7f);
                }
            }
        }
    }

    void plasmas(ModeCtx& c) {
        for (Plasma& p : plasma_) {
            const vec3 np = p.p + p.v * c.dt;
            p.life -= c.dt;
            CastHit h;
            if (c.world && c.world->sphereCast(p.p, 0.1f, glm::normalize(p.v), glm::length(p.v) * c.dt, h)) { p.life = 0; c.gore->splat(h.point, h.normal, 0.3f, false); }
            if (glm::length(np - (c.head + vec3(0, -0.15f, 0))) < 0.55f) { p.life = 0; hurtPlayer(c, 14.0f, p.p); }
            p.p = np;
        }
        plasma_.erase(std::remove_if(plasma_.begin(), plasma_.end(), [](const Plasma& p) { return p.life <= 0; }), plasma_.end());
    }

    // ---- the crew ----
    void crew(ModeCtx& c) {
        static const vec3 seats[3] = {{-0.95f, 1.05f, 3.0f}, {0.95f, 1.05f, 5.2f}, {-0.9f, 1.05f, 7.4f}};
        for (Crew& cr : crew_) {
            cr.cd -= c.dt;
            cr.flash = std::max(0.0f, cr.flash - c.dt);
            cr.fig.pos = truckWorld(seats[cr.seat % 3] + vec3(0, 0.55f, 0));
            const float outward = truck_.yaw + (seats[cr.seat % 3].x < 0 ? -kPi * 0.5f : kPi * 0.5f);
            cr.fig.yaw = outward;
            cr.fig.lookAt = cr.fig.pos + vec3(std::sin(outward), 0, std::cos(outward)) * 5.0f;
            cr.fig.hasLook = true;
            Enemy* best = nullptr;
            float bd = 34.0f;
            for (Enemy& e : enemies_) {
                if (!e.alive) continue;
                const float d = glm::length(e.pos - cr.fig.pos);
                if (d < bd) { bd = d; best = &e; }
            }
            if (best) {
                cr.aim = best->pos + vec3(0, 1.1f, 0);
                cr.fig.lookAt = cr.aim;
                if (cr.cd <= 0) {
                    cr.cd = rng_.range(0.7f, 1.2f);
                    cr.flash = 0.07f;
                    c.sfx(SND_SHOT, cr.fig.pos, 0.6f);
                    tracers_.push_back({cr.fig.pos + vec3(0, 0.2f, 0), cr.aim, 0.05f});
                    if (rng_.chance(0.65f)) hurtEnemy(c, *best, 16.0f, cr.aim - cr.fig.pos);
                }
            }
        }
    }

    // ---- guns and fists ----
    void guns(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            Item* it = c.items->held(h);
            reload_[h] = std::max(0.0f, reload_[h] - c.dt);
            cd_[h] = std::max(0.0f, cd_[h] - c.dt);
            if (!it || (it->kind != I_PISTOL && it->kind != I_SHOTGUN)) continue;
            const int mag = it->kind == I_PISTOL ? 12 : 6;
            if (it->ammo <= 0 && reload_[h] <= 0 && ammo_ > 0) { const int n = std::min(mag, ammo_); it->ammo = n; ammo_ -= n; reload_[h] = 0.9f; c.sfx(SND_CLICK, it->pos, 0.8f); }
            if (!trigEdge_[h] || cd_[h] > 0 || reload_[h] > 0) continue;
            if (it->ammo <= 0) { c.sfx(SND_EMPTY, it->pos, 0.8f); continue; }
            --it->ammo;
            const bool shot = it->kind == I_SHOTGUN;
            cd_[h] = shot ? 0.85f : 0.2f;
            const vec3 o = c.hands[h].pos + c.hands[h].forward() * 0.25f, fw = glm::normalize(c.hands[h].forward());
            c.sfx(shot ? SND_SHOTGUN : SND_SHOT, o, 1.0f);
            c.haptic(h, shot ? 1.0f : 0.7f);
            for (Enemy& e : enemies_) if (e.alive && glm::length(e.pos - c.head) < 45.0f) e.aggro = true;
            const int pellets = shot ? 7 : 1;
            for (int p = 0; p < pellets; ++p) fire(c, o, shot ? glm::normalize(fw + rng_.unit() * 0.07f) : fw, shot ? 15.0f : 26.0f, shot ? 24.0f : 70.0f);
        }
    }
    void fire(ModeCtx& c, const vec3& o, const vec3& d, float dmg, float range) {
        float best = range;
        Enemy* hit = nullptr;
        bool head = false;
        CastHit wh;
        if (c.world && c.world->sphereCast(o, 0.0f, d, range, wh)) best = wh.distance;
        for (Enemy& e : enemies_) {
            if (!e.alive) continue;
            const float sc = e.kind == E_BRUTE ? 1.5f : 1.0f;
            auto ray = [&](const vec3& ctr, float rad) { const vec3 oc = ctr - o; const float t = glm::dot(oc, d); if (t < 0 || t > best) return -1.0f; return glm::length(oc - d * t) < rad ? t : -1.0f; };
            const float th = ray(e.pos + vec3(0, 1.55f * sc, 0), 0.22f * sc), tc = ray(e.pos + vec3(0, 0.9f * sc, 0), 0.42f * sc);
            if (th >= 0 && th < best) { best = th; hit = &e; head = true; }
            else if (tc >= 0 && tc < best) { best = tc; hit = &e; head = false; }
        }
        tracers_.push_back({o, o + d * best, 0.05f});
        if (hit) { hurtEnemy(c, *hit, head ? dmg * 2.5f : dmg, d); c.sfxUi(SND_HITMARK, 0.6f); }
        else if (c.world && best < range) c.gore->splat(wh.point, wh.normal, 0.15f, false);
    }
    void melee(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            const float sp = glm::length(c.hands[h].vel);
            if (sp < 4.0f || c.items->held(h)) continue;
            for (Enemy& e : enemies_) {
                if (!e.alive || e.flash > 0) continue;
                const vec3 ctr = e.pos + vec3(0, 1.0f, 0);
                if (glm::length(c.hands[h].pos - ctr) < 0.7f) {
                    hurtEnemy(c, e, 12.0f + sp * 2.0f, c.hands[h].vel);
                    c.sfx(SND_SLAP, e.pos, 0.8f);
                    c.haptic(h, 0.6f);
                }
            }
        }
    }

    // ---- loot ----
    void pop(const vec3& p, const std::string& s, int color) { pops_.push_back({p, s, 1.8f, color}); }

    void lootCrates(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            if (!sqEdge_[h] || c.items->held(h)) continue;
            for (size_t i = 0; i < info_.loot.size(); ++i) {
                if (opened_[i]) continue;
                const vec3 p = O_ + info_.loot[i].pos;
                if (glm::length(c.hands[h].pos - p) > 0.6f) continue;
                opened_[i] = true;
                open(c, i);
                break;
            }
        }
    }
    void open(ModeCtx& c, size_t i) {
        const int tier = info_.loot[i].tier;
        const vec3 p = O_ + info_.loot[i].pos + vec3(0, 0.4f, 0);
        c.sfx(SND_PICKUP, p, 0.8f);
        c.sfx(SND_DOOR, p, 0.4f, 1.4f);
        c.haptic(-1, 0.3f);
        const float r = rng_.f();
        auto val = [&](int lo, int hi) { return (int)std::lround(rng_.range((float)lo, (float)hi) * (1.0f + 0.9f * tier)); };
        if (tier >= 2 && r < 0.6f) { const int v = val(60, 110); loot_ += v; pop(p, "ALIEN TECH $" + std::to_string(v), DC_SLIME); }
        else if (r < 0.28f) { const int v = val(8, 16); loot_ += v; pop(p, "SCRAP $" + std::to_string(v), DC_WHITE); }
        else if (r < 0.46f) { const int v = val(6, 12); loot_ += v; pop(p, "CANNED FOOD $" + std::to_string(v), DC_WHITE); }
        else if (r < 0.62f) { const int n = 12 + 6 * tier; ammo_ += n; pop(p, "+" + std::to_string(n) + " AMMO", DC_YELLOW); }
        else if (r < 0.76f) { const float f = 18.0f + 8.0f * tier; truck_.fuel = std::min(tankMax(), truck_.fuel + f); pop(p, "FUEL CAN +" + std::to_string((int)f) + "%", DC_ORANGE); c.sfxUi(SND_COIN, 0.5f); }
        else if (r < 0.88f) { ++meds_; pop(p, "MEDKIT", DC_GREEN); }
        else { const int v = val(22, 40); loot_ += v; pop(p, "ELECTRONICS $" + std::to_string(v), DC_CYAN); }
    }

    // ---- the town: panels and shops ----
    void place(UiPanel& p, const RoadStation& st, float hw, float hh, float h = 1.8f) {
        p.center = O_ + st.pos + st.n * 0.35f + vec3(0, h, 0);
        p.right = glm::normalize(glm::cross(vec3(0, 1, 0), st.n));
        p.up = vec3(0, 1, 0);
        p.hw = hw; p.hh = hh;
    }
    void refreshPanels(ModeCtx& c) {
        char buf[96];
        {   // general store
            UiPanel& p = ui_.panel(P_STORE);
            place(p, info_.store, 1.2f, 0.95f);
            p.title = "GENERAL STORE"; p.accent = DC_SKY;
            p.clearContent();
            std::snprintf(buf, sizeof buf, "CASH $%d", cash_); p.text(buf, 0, 0.62f, 0.011f, DC_GREEN);
            p.add(B_MED, "MEDKIT  $50", 0, 0.38f, 1.0f, 0.1f, cash_ >= 50 ? DC_WHITE : DC_STONE, cash_ >= 50);
            std::snprintf(buf, sizeof buf, "AMMO PACK +24  $30   (HAVE %d)", ammo_); p.add(B_AMMO, buf, 0, 0.14f, 1.0f, 0.1f, cash_ >= 30 ? DC_WHITE : DC_STONE, cash_ >= 30);
            p.add(B_SHOTGUN, "SHOTGUN  $220", 0, -0.1f, 1.0f, 0.1f, cash_ >= 220 ? DC_WHITE : DC_STONE, cash_ >= 220);
            std::snprintf(buf, sizeof buf, "MEDKITS %d - USED AT LOW HEALTH", meds_); p.text(buf, 0, -0.42f, 0.008f, DC_STONE);
            p.text("GRIP A GUN. TRIGGER FIRES.", 0, -0.6f, 0.008f, DC_STONE);
        }
        {   // garage
            UiPanel& p = ui_.panel(P_GARAGE);
            place(p, info_.garage, 1.2f, 0.95f);
            p.title = "GARAGE"; p.accent = DC_ORANGE;
            p.clearContent();
            std::snprintf(buf, sizeof buf, "CASH $%d   TRUCK %d%%", cash_, (int)std::lround(truck_.hp)); p.text(buf, 0, 0.62f, 0.010f, DC_GREEN);
            const int tc = 250 + 120 * tankLv_, ec = 300 + 150 * engLv_, ac = 180 + 90 * armLv_, rc = (int)std::lround((100.0f - truck_.hp) * 1.2f);
            std::snprintf(buf, sizeof buf, tankLv_ >= 3 ? "BIGGER TANK  MAX" : "BIGGER TANK +30%%  $%d", tc); p.add(B_TANK, buf, 0, 0.4f, 1.05f, 0.09f, tankLv_ < 3 && cash_ >= tc ? DC_WHITE : DC_STONE, tankLv_ < 3 && cash_ >= tc);
            std::snprintf(buf, sizeof buf, engLv_ >= 3 ? "ENGINE  MAX" : "ENGINE +10%%  $%d", ec); p.add(B_ENGINE, buf, 0, 0.19f, 1.05f, 0.09f, engLv_ < 3 && cash_ >= ec ? DC_WHITE : DC_STONE, engLv_ < 3 && cash_ >= ec);
            std::snprintf(buf, sizeof buf, armLv_ >= 3 ? "ARMOUR  MAX" : "ARMOUR -20%% DAMAGE  $%d", ac); p.add(B_ARMOR, buf, 0, -0.02f, 1.05f, 0.09f, armLv_ < 3 && cash_ >= ac ? DC_WHITE : DC_STONE, armLv_ < 3 && cash_ >= ac);
            std::snprintf(buf, sizeof buf, "REPAIR TRUCK  $%d", rc); p.add(B_REPAIR, buf, 0, -0.23f, 1.05f, 0.09f, rc > 0 && cash_ >= rc ? DC_WHITE : DC_STONE, rc > 0 && cash_ >= rc);
            std::snprintf(buf, sizeof buf, "TANK %d   ENGINE %d   ARMOUR %d", tankLv_, engLv_, armLv_); p.text(buf, 0, -0.5f, 0.008f, DC_STONE);
        }
        {   // sell depot
            UiPanel& p = ui_.panel(P_SELL);
            place(p, info_.sell, 1.0f, 0.7f);
            p.title = "SELL DEPOT"; p.accent = DC_YELLOW;
            p.clearContent();
            std::snprintf(buf, sizeof buf, "LOOT IN YOUR BAG  $%d", loot_); p.text(buf, 0, 0.35f, 0.011f, DC_YELLOW);
            p.add(B_SELL, loot_ > 0 ? "SELL EVERYTHING" : "NOTHING TO SELL", 0, 0.02f, 0.8f, 0.1f, loot_ > 0 ? DC_GREEN : DC_STONE, loot_ > 0);
            std::snprintf(buf, sizeof buf, "CASH $%d", cash_); p.text(buf, 0, -0.32f, 0.011f, DC_GREEN);
        }
        {   // the nearest pump, when the truck or you are close
            const RoadStation* best = nullptr;
            float bd = 22.0f;
            for (const RoadStation& st : info_.pumps) {
                const float d = std::min(glm::length(O_ + st.pos - c.head), glm::length(O_ + st.pos - truckWorld({0, 0, 4})));
                if (d < bd) { bd = d; best = &st; }
            }
            if (!best) ui_.remove(P_PUMP);
            else {
                UiPanel& p = ui_.panel(P_PUMP);
                place(p, *best, 0.95f, 0.6f, 2.0f);
                p.title = "FUEL PUMP"; p.accent = DC_RED;
                p.clearContent();
                std::snprintf(buf, sizeof buf, "TANK %d%%   CASH $%d", (int)std::lround(100.0f * truck_.fuel / tankMax()), cash_); p.text(buf, 0, 0.32f, 0.010f, DC_WHITE);
                const bool full = truck_.fuel >= tankMax() - 0.5f;
                p.add(B_FUEL10, "+10% FUEL  $10", 0, 0.05f, 0.8f, 0.09f, !full && cash_ >= 10 ? DC_WHITE : DC_STONE, !full && cash_ >= 10);
                const int need = (int)std::ceil((tankMax() - truck_.fuel) / 10.0f) * 10;
                std::snprintf(buf, sizeof buf, "FILL THE TANK  $%d", need); p.add(B_FUEL_FULL, buf, 0, -0.2f, 0.8f, 0.09f, !full && cash_ >= need ? DC_GREEN : DC_STONE, !full && cash_ >= need);
                p.text("PARK THE TRUCK CLOSE", 0, -0.42f, 0.007f, DC_STONE);
            }
        }
    }

    void click(int b, ModeCtx& c) {
        auto ok = [&] { c.sfxUi(SND_CONFIRM, 0.7f); };
        auto bad = [&] { c.sfxUi(SND_BUZZ, 0.5f); };
        auto spend = [&](int n) { if (cash_ < n) { bad(); return false; } cash_ -= n; ok(); return true; };
        const bool near = true;
        (void)near;
        switch (b) {
        case B_MED: if (spend(50)) ++meds_; break;
        case B_AMMO: if (spend(30)) ammo_ += 24; break;
        case B_SHOTGUN: if (spend(220)) c.items->spawn(I_SHOTGUN, c.head + vec3(0, 0.1f, 0) + glm::normalize(flat(c.fwd) + vec3(0, 0.001f, 0)) * 0.7f); break;
        case B_TANK: { const int cost = 250 + 120 * tankLv_; if (tankLv_ < 3 && spend(cost)) { ++tankLv_; truck_.fuel = std::min(tankMax(), truck_.fuel + 30.0f); } break; }
        case B_ENGINE: { const int cost = 300 + 150 * engLv_; if (engLv_ < 3 && spend(cost)) ++engLv_; break; }
        case B_ARMOR: { const int cost = 180 + 90 * armLv_; if (armLv_ < 3 && spend(cost)) ++armLv_; break; }
        case B_REPAIR: { const int cost = (int)std::lround((100.0f - truck_.hp) * 1.2f); if (cost > 0 && spend(cost)) truck_.hp = 100.0f; break; }
        case B_SELL: if (loot_ > 0) { cash_ += loot_; c.prog->quest(Q_SELL_LOOT, loot_); pop(c.head + vec3(0, 0.6f, 0), "SOLD $" + std::to_string(loot_), DC_GREEN); loot_ = 0; c.sfxUi(SND_COIN, 0.8f); } else bad(); break;
        case B_FUEL10: if (truck_.fuel < tankMax() - 0.5f && spend(10)) truck_.fuel = std::min(tankMax(), truck_.fuel + 10.0f); break;
        case B_FUEL_FULL: { const int need = (int)std::ceil((tankMax() - truck_.fuel) / 10.0f) * 10; if (need > 0 && spend(need)) truck_.fuel = tankMax(); break; }
        default: break;
        }
        refreshPanels(c);
    }

    void townLife(ModeCtx& c) {
        // inside the walls you recover
        const vec3 l = local(c.head);
        if (inTown(info_, l.x, l.z) && hp_ < kHpMax) {
            townHealT_ += c.dt;
            if (townHealT_ > 0.5f) { townHealT_ = 0; hp_ = std::min(kHpMax, hp_ + 3.0f); }
        }
    }

    void win(ModeCtx& c) {
        const float km = meters_ / 1000.0f;
        report_.won = true;
        report_.title = "MADE IT TO AREA 51";
        report_.xp = 220 + kills_ * 3 + (party_ - 1) * 10;
        report_.scraps = 60 + cash_ / 6;
        report_.research = 8;
        report_.lines = {"DISTANCE: " + fmt1(km) + " KM", "KILLS: " + std::to_string(kills_), "CASH: $" + std::to_string(cash_)};
        finish(c, true);
    }

    // ---- drawing the enemies: chunky blocks, in the spirit of the game this is based on ----
    void part(DecorBuilder& b, const mat4& root, const vec3& at, const vec3& half, float rotX, int color, bool glow = false, const vec3& pivot = vec3(0)) const {
        // `at` is the centre of the box relative to its pivot; the pivot sits at `pivot` in the body frame and swings about x
        const mat4 M = root * glm::translate(glm::mat4(1.0f), pivot) * glm::rotate(glm::mat4(1.0f), rotX, vec3(1, 0, 0)) * glm::translate(glm::mat4(1.0f), at);
        b.boxM(M, half, color, glow);
    }
    void drawEnemy(DecorBuilder& b, const Enemy& e, float time) const {
        const bool alien = e.kind >= E_ALIEN;
        const float sc = e.kind == E_BRUTE ? 1.5f : 1.0f;
        float lie = 0;
        vec3 pos = e.pos;
        if (!e.alive) { lie = -std::min(1.0f, e.deadT * 3.0f) * kPi * 0.5f; pos.y -= std::max(0.0f, e.deadT - 6.0f) * 0.4f; }
        const mat4 root = glm::translate(glm::mat4(1.0f), pos) * glm::rotate(glm::mat4(1.0f), e.yaw, vec3(0, 1, 0)) * glm::rotate(glm::mat4(1.0f), lie, vec3(1, 0, 0)) * glm::scale(glm::mat4(1.0f), vec3(sc));
        static const int shirts[4] = {DC_RED, DC_NAVY, DC_TEAL, DC_BROWN}, pants[3] = {DC_NAVY, DC_BROWN, DC_METAL_DK};
        const int skin = e.flash > 0 ? DC_WHITE : (alien ? (e.kind == E_BRUTE ? DC_STONE : DC_ASH) : DC_MOSS);
        const int shirt = alien ? (e.kind == E_BRUTE ? DC_METAL_DK : DC_STONE) : shirts[(int)(e.seed * 4) % 4];
        const int pant = alien ? DC_STONE : pants[(int)(e.seed * 3) % 3];
        const bool walking = e.alive && e.aggro;
        const float sw = walking ? std::sin(e.phase) * 0.7f : std::sin(e.phase) * 0.08f;
        // legs
        part(b, root, {0, -0.22f, 0}, {0.09f, 0.22f, 0.09f}, sw, pant, false, {-0.11f, 0.46f, 0});
        part(b, root, {0, -0.22f, 0}, {0.09f, 0.22f, 0.09f}, -sw, pant, false, {0.11f, 0.46f, 0});
        // torso
        part(b, root, {0, 0, 0}, {0.23f, 0.25f, 0.12f}, 0, shirt, false, {0, 0.72f, 0});
        if (!alien && e.seed > 0.5f) part(b, root, {0.08f, -0.05f, 0.121f}, {0.06f, 0.1f, 0.01f}, 0, DC_BLOOD, false, {0, 0.72f, 0});   // a stain
        // head
        if (alien) {
            b.ellipsoid(vec3(root * glm::vec4(0, 1.2f, 0.02f, 1)), vec3(0.2f, 0.25f, 0.2f) * sc, skin, e.yaw);
            for (int sd = -1; sd <= 1; sd += 2) b.ellipsoid(vec3(root * glm::vec4(sd * 0.09f, 1.22f, 0.16f, 1)), vec3(0.07f, 0.045f, 0.03f) * sc, DC_BLACK, e.yaw, false, 3, 6);
            b.ellipsoid(vec3(root * glm::vec4(0, 1.0f, 0.0f, 1)), vec3(0.04f) * sc, DC_SLIME, 0, true, 3, 5);
        } else {
            part(b, root, {0, 0, 0}, {0.17f, 0.17f, 0.17f}, 0, skin, false, {0, 1.14f, 0});
            for (int sd = -1; sd <= 1; sd += 2) part(b, root, {sd * 0.07f, 0.03f, 0.171f}, {0.03f, 0.03f, 0.01f}, 0, DC_RED, true, {0, 1.14f, 0});   // glowing eyes
            part(b, root, {0, -0.07f, 0.171f}, {0.07f, 0.015f, 0.01f}, 0, DC_BLOOD_BRIGHT, false, {0, 1.14f, 0});
        }
        // arms: zombies reach out in front, aliens hold a glowing blaster
        const float reach = alien ? -0.3f : -1.45f;
        part(b, root, {0, -0.22f, 0}, {0.07f, 0.22f, 0.07f}, reach + (walking ? sw * 0.12f : 0), skin, false, {-0.3f, 0.94f, 0});
        part(b, root, {0, -0.22f, 0}, {0.07f, 0.22f, 0.07f}, reach - (walking ? sw * 0.12f : 0), skin, false, {0.3f, 0.94f, 0});
        if (alien && e.alive) {
            const float pulse = 0.6f + 0.4f * std::sin(time * 6.0f + e.seed * 9.0f);
            part(b, root, {0, 0.0f, 0.3f}, {0.04f, 0.04f, 0.22f}, 0, DC_METAL_DK, false, {0.3f, 0.78f, 0.1f});
            part(b, root, {0, 0.0f, 0.55f}, {0.05f * pulse, 0.05f * pulse, 0.05f}, 0, DC_SLIME, true, {0.3f, 0.78f, 0.1f});
        }
    }

    // ---- state ----
    RoadInfo info_;
    vec3 O_{0};
    bool built_ = false;
    Ui ui_;
    Truck truck_;
    DecorMesh truckMesh_;
    std::vector<vec3> truckColPos_;
    std::vector<uint32_t> truckColIdx_;
    bool colDirty_ = false, truckMoved_ = false;
    std::vector<Enemy> enemies_;
    std::vector<Plasma> plasma_;
    std::vector<Popup> pops_;
    std::vector<Tracer> tracers_;
    std::vector<Crew> crew_;
    std::vector<bool> spawned_, opened_;
    Rng rng_;
    int party_ = 1;
    float hp_ = kHpMax;
    int cash_ = 120, loot_ = 0, ammo_ = 36, meds_ = 0, tankLv_ = 0, engLv_ = 0, armLv_ = 0, kills_ = 0, pistol_ = -1;
    float meters_ = 0, kmCredited_ = 0, nextAmbush_ = -150.0f, fuelAccum_ = 0, engineT_ = 0, hapT_ = 0, panelT_ = 0, townHealT_ = 0, banner_ = 0;
    int grab_ = -1, musicState_ = -1;
    float wheelAngle0_ = 0, grabAngle0_ = 0;
    bool riding_ = false, outOfFuel_ = false;
    float reload_[2] = {0, 0}, cd_[2] = {0, 0};
    bool prevTrig_[2] = {false, false}, prevSq_[2] = {false, false}, sqEdge_[2] = {false, false}, trigEdge_[2] = {false, false};
    vec3 fwd_{0, 0, -1};
    std::string bannerLine_, bannerSub_;
};
}  // namespace

std::unique_ptr<Mode> makeRoadMode() { return std::make_unique<RoadMode>(); }

#include <algorithm>
#include <cstdio>
#include <cstdlib>

#include <glm/gtc/matrix_transform.hpp>

#include "ape/bots.h"
#include "ape/modes.h"
#include "ape/road.h"
#include "ape/road_fx.h"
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

enum Panel { P_STORE = 1, P_GARAGE, P_SELL, P_PUMP, P_HELP, P_RESTOCK, P_CONSOLE };
enum Btn { B_MED = 1, B_AMMO, B_CELLS, B_TANK, B_ENGINE, B_ARMOR, B_REPAIR, B_SELL, B_FUEL10, B_FUEL_FULL, B_SHELLS, B_ROCKETS, B_REFILL, B_HEAL, B_KITBUY, B_OVERRIDE };
enum EnemyKind { E_ZOMBIE, E_RUNNER, E_LEAPER, E_ALIEN, E_BRUTE };
enum BossKind { BK_WALKER, BK_WORM, BK_BEAST, BK_COUNT, BK_OVERMIND };

vec3 rotY(const vec3& v, float yaw) { const float c = std::cos(yaw), s = std::sin(yaw); return {c * v.x + s * v.z, v.y, -s * v.x + c * v.z}; }
float wrapAngle(float a) { while (a > kPi) a -= 2 * kPi; while (a < -kPi) a += 2 * kPi; return a; }

struct Truck {
    float x = 0, z = -44.0f, yaw = 0, v = 0, wheel = 0, fuel = 15.0f, hp = 100.0f;
};
struct Enemy {
    int kind = E_ZOMBIE;
    vec3 pos{0};
    float yaw = 0, hp = 40, phase = 0, atk = 0, flash = 0, deadT = 0, shoot = 2, board = 0, seed = 0, leapT = 0, leapCd = 1.5f, roarT = 3.0f;
    vec3 leapFrom{0}, leapTo{0};
    bool alive = true, aggro = false, boarded = false, elite = false;
    int poi = -1;
};
// something flying at the truck or the player: plasma, rockets, acid, rocks
struct Plasma { vec3 p, v; float life; float dmg = 14.0f, tdmg = 5.0f, r = 0.5f; int kind = 0; bool grav = false; };
// our own heavy rounds (flak, rockets) and their blasts
struct Shot { vec3 p, v; int kind; float life; };
struct Boom { vec3 p; float t, r; int color; };
struct Mount { int kind; vec3 local; vec3 aim; int grab = -1; float cd = 0, charge = 0; };
struct Boss {
    int kind = -1;
    bool active = false, dead = false;
    vec3 pos{0};
    float yaw = 0, hp = 0, maxHp = 1, t = 0, atk = 3, flash = 0, stride = 0, aux = 0, aux2 = 0, stT = 0;
    int phase = 0;
    vec3 mark{0};     // where a slam or charge is aimed
};
struct Popup { vec3 p; std::string s; float t; int color; };
struct Tracer { vec3 a, b; float life; float r = 0.006f; int color = DC_YELLOW; };
// the Area 51 raid
struct Raid {
    int stage = 0;                     // 0 on the road, 1 yard, 2 atrium, 3 lab, 4 core
    bool waves[5] = {false, false, false, false, false};
    float nodeHp[3] = {90, 90, 90};
    bool nodeAlive[3] = {true, true, true};
    float door[3] = {0, 0, 0};         // 0 shut .. 1 open
    bool unlocked[3] = {false, false, false};
    bool keyDropped = false, wardenDown = false;
    float alarmT = 0, beamA = 0, beamHurt = 0, addsT = 8.0f, orbT = 3.0f;
    int lastDoorState = -1;
};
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
        enemies_.clear(); plasma_.clear(); pops_.clear(); tracers_.clear(); crew_.clear(); shots_.clear(); booms_.clear();
        raid_ = Raid(); doorsDirty_ = true;
        cells_ = 60; shells_ = 24; rockets_ = 6; pourT_[0] = pourT_[1] = 0; mercyT_ = 0; boss_ = Boss(); bossNext_ = 0; bossKills_ = 0; stepDist_ = 0; lastHeadL_ = vec3(0);
        static const int mk[4] = {roadfx::M_RAIL, roadfx::M_FLAK, roadfx::M_ROCKET, roadfx::M_ARC};
        static const vec3 mp[4] = {{0, 2.15f, 8.7f}, {-1.25f, 2.15f, 6.2f}, {1.25f, 2.15f, 6.2f}, {-1.25f, 2.15f, 3.4f}};
        mounts_.clear();
        for (int i = 0; i < 4; ++i) { Mount m; m.kind = mk[i]; m.local = mp[i]; m.aim = glm::normalize(vec3(i == 1 ? -0.6f : (i == 2 ? 0.6f : 0.0f), 0.25f, i == 0 ? 1.0f : -0.6f)); mounts_.push_back(m); }
        std::fill(spawned_.begin(), spawned_.end(), false);
        std::fill(opened_.begin(), opened_.end(), false);
        hp_ = kHpMax; cash_ = 120; loot_ = 0; ammo_ = 36; meds_ = 0;
        tankLv_ = engLv_ = armLv_ = 0;
        if (c.prog) { tankLv_ = c.prog->benchTank; engLv_ = c.prog->benchEngine; armLv_ = c.prog->benchArmor; const int al = c.prog->benchAmmo; cells_ += 4 * al; shells_ += 2 * al; rockets_ += al; }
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
        pistol_ = c.items->spawn(I_PISTOL, truckWorld(vec3(-1.2f, 1.3f, 1.4f)));
        c.items->spawn(I_RIFLE, truckWorld(vec3(-1.2f, 1.3f, 2.1f)));
        c.items->spawn(I_SHOTGUN, truckWorld(vec3(-1.2f, 1.3f, 2.8f)));
        c.items->spawn(I_REPAIR, truckWorld(vec3(1.2f, 1.3f, 1.4f)));
        if (const char* bz = std::getenv("OODIE_BOSS")) forceBoss_ = std::atoi(bz);
        if (const char* z = std::getenv("OODIE_ROAD_Z")) {   // screenshots: start further up the road
            truck_.z = (float)std::atof(z); truck_.x = roadCenterX(truck_.z); rebuildTruck(true); nextAmbush_ = truck_.z - 100.0f;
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
        mounts(c);
        supplies(c);
        shots(c);
        bosses(c);
        raid(c);
        enemies(c);
        plasmas(c);
        footsteps(c);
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

    float moveIntensity() const override { return riding_ ? std::clamp(std::fabs(truck_.v) / (maxSpeed() + 0.1f), 0.0f, 1.0f) * 0.55f + std::min(0.35f, shake_) : 0.0f; }
    float debugGet(const char* what) const override {
        const std::string w = what;
        if (w == "fuel") return truck_.fuel;
        if (w == "x") return truck_.x;
        if (w == "z") return truck_.z;
        if (w == "yaw") return truck_.yaw;
        if (w == "v") return truck_.v;
        if (w == "hp") return hp_;
        if (w == "kills") return (float)kills_;
        if (w == "bosshp") return boss_.active ? boss_.hp : -1.0f;
        if (w == "bossdead") return boss_.dead ? 1.0f : 0.0f;
        if (w == "cells") return (float)cells_;
        if (w == "hull") return truck_.hp;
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
        else if (w == "boss") forceBoss_ = (int)v;
        else if (w == "cells") cells_ = (int)v;
        else if (w == "bosshp") boss_.hp = v;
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
        for (const Tracer& t : tracers_) b.capsule(t.a, t.b, t.r, t.color, 4, true);
        // the crew
        for (const Crew& cr : crew_) {
            drawApe(b, cr.fig, eye);
            if (cr.flash > 0) b.box(cr.fig.pos + glm::normalize(cr.aim - cr.fig.pos) * 0.5f, vec3(0.07f), 0, DC_YELLOW, true);
        }
        {   // blowing dust in a storm, glowing spores in the fog
            const float p = std::clamp(-local(eye).z / 2400.0f, 0.0f, 1.0f), st = stormAt(p), fg = fogAt(p);
            const int n = (int)(70.0f * st + 40.0f * fg);
            for (int i = 0; i < n; ++i) {
                const float u = i * 12.9898f;
                const vec3 base(std::fmod(std::fabs(std::sin(u) * 43758.5453f), 1.0f), std::fmod(std::fabs(std::sin(u * 1.7f) * 24634.63f), 1.0f), std::fmod(std::fabs(std::sin(u * 2.3f) * 17311.3f), 1.0f));
                vec3 q = (base - vec3(0.5f)) * vec3(40.0f, 12.0f, 40.0f);
                q += vec3(-time * (st > 0 ? 18.0f : 1.5f), 0, time * (st > 0 ? 6.0f : 0.5f)) * (0.6f + base.y);
                q.x = std::fmod(q.x + 2000.0f, 40.0f) - 20.0f; q.z = std::fmod(q.z + 2000.0f, 40.0f) - 20.0f;
                const vec3 w = eye + q + vec3(0, -2.0f, 0);
                if (i < (int)(70.0f * st)) b.box(w, {0.35f, 0.012f, 0.02f}, time * 0.2f + u, DC_TAN);
                else b.ellipsoid(w, vec3(0.04f + 0.03f * std::sin(time * 3.0f + u)), (i & 1) ? DC_SLIME : DC_MINT, 0, true, 3, 5);
            }
        }
        drawBoss(b, eye, time);
        if (truck_.z < -2150.0f || local(eye).z < info_.raid.yardZ0 + 90.0f) {
            const RaidInfo& R = info_.raid;
            for (int i = 0; i < 3; ++i) {
                const vec3 dp = doorPos(i);
                const float hw = doorHalf(i), h = i == 2 ? 7.2f : 6.4f, lift = raid_.door[i] * (h + 0.4f);
                b.box(dp + vec3(0, h * 0.5f + lift, 0), {hw, h * 0.5f, 0.45f}, 0, DC_METAL_DK, false);
                for (int k = 0; k < 6; ++k) b.box(dp + vec3(-hw + 0.5f + k * (2 * hw - 1.0f) / 5.0f, h * 0.5f + lift, 0.46f), {0.28f, h * 0.5f - 0.1f, 0.03f}, 0, k % 2 ? DC_HAZARD : DC_METAL, false);
                b.box(dp + vec3(0, h + 0.5f, 0.5f), {hw + 0.4f, 0.35f, 0.3f}, 0, raid_.unlocked[i] ? DC_GREEN : DC_NEON_RED, true);
                b.textCentered(i == 0 ? "CHECKPOINT 1" : i == 1 ? "CHECKPOINT 2" : "CORE", dp + vec3(0, 3.0f + lift, 0.52f), vec3(1, 0, 0), vec3(0, 1, 0), 0.05f, raid_.unlocked[i] ? DC_GREEN : DC_RED, true);
            }
            for (int i = 0; i < 3; ++i) {
                const vec3 n = nodeCentre(i);
                if (raid_.nodeAlive[i]) {
                    const float f = 0.8f + 0.2f * std::sin(time * 6.0f + i * 2.0f);
                    b.ellipsoid(n, vec3(0.75f * f), DC_NEON_RED, 0, true, 5, 8);
                    b.ellipsoid(n, vec3(1.1f), DC_ORANGE, 0, true, 4, 8);
                    for (int k = 0; k < 3; ++k) { const float a = time * 2.0f + k * 2.094f + i; b.ellipsoid(n + vec3(std::sin(a) * 1.3f, std::sin(a * 1.3f) * 0.3f, std::cos(a) * 1.3f), vec3(0.13f), DC_YELLOW, 0, true, 3, 5); }
                    b.box(n + vec3(0, 1.4f, 0), {0.5f * raid_.nodeHp[i] / 90.0f, 0.06f, 0.06f}, 0, DC_YELLOW, true);
                } else b.ellipsoid(n - vec3(0, 0.6f, 0), vec3(0.5f, 0.25f, 0.5f), DC_BLACK, 0, false, 3, 6);
            }
            // the sweeping beams
            if (boss_.active && boss_.kind == BK_OVERMIND && !boss_.dead && boss_.phase >= 1) {
                const vec3 cc = O_ + R.coreCentre;
                for (int k = 0; k < (boss_.phase >= 2 ? 3 : 2); ++k) {
                    const float a = raid_.beamA + k * (boss_.phase >= 2 ? 2.094f : 3.14159f);
                    const vec3 dir(std::sin(a), 0, std::cos(a));
                    b.capsule(vec3(cc.x, O_.y + 1.35f, cc.z) + dir * 1.0f, vec3(cc.x, O_.y + 1.35f, cc.z) + dir * 30.0f, 0.1f, DC_NEON_RED, 5, true);
                    b.capsule(vec3(cc.x, O_.y + 1.35f, cc.z) + dir * 1.0f, vec3(cc.x, O_.y + 1.35f, cc.z) + dir * 30.0f, 0.04f, DC_WHITE, 4, true);
                }
            }
        }
        for (const Boom& bm : booms_) {
            if (bm.t < 0) continue;
            const float k = bm.t / 0.5f;
            b.ellipsoid(bm.p, vec3(bm.r * (0.25f + 0.75f * k)), bm.color, 0, true, 5, 8);
            b.ellipsoid(bm.p, vec3(bm.r * (0.15f + 0.4f * k)), DC_YELLOW, 0, true, 4, 6);
        }
        for (const Mount& m : mounts_) {
            const vec3 pv = mountPivot(m);
            roadfx::drawMount(b, m.kind, pv, mountAim(m), truckWorld({m.local.x, 1.05f, m.local.z}), m.grab >= 0, m.charge, time);
            const char* nm = roadfx::mountName(m.kind);
            char am[40];
            const int n = m.kind == roadfx::M_FLAK ? shells_ : m.kind == roadfx::M_ROCKET ? rockets_ : cells_;
            std::snprintf(am, sizeof am, "%s %d", m.kind == roadfx::M_FLAK ? "SHELLS" : m.kind == roadfx::M_ROCKET ? "ROCKETS" : "CELLS", n);
            const vec3 rt = rotY({1, 0, 0}, truck_.yaw);
            const vec3 plate = truckWorld({m.local.x, 1.62f, m.local.z + 0.0f}) + rotY({0, 0, 0.2f}, truck_.yaw);
            b.textCentered(nm, plate + vec3(0, 0.08f, 0), rt, vec3(0, 1, 0), 0.0085f, DC_WHITE, true);
            b.textCentered(am, plate - vec3(0, 0.02f, 0), rt, vec3(0, 1, 0), 0.0075f, n > 0 ? DC_GREEN : DC_RED, true);
        }
        // the fuel port and the hull socket
        {
            const mat4 M = truckM();
            const vec3 rt = rotY({1, 0, 0}, truck_.yaw);
            const float lowFuel = truck_.fuel / tankMax() < 0.2f ? 0.5f + 0.5f * std::sin(time * 8.0f) : 1.0f;
            b.boxM(M * glm::translate(mat4(1.0f), vec3(1.52f, 1.3f, 1.2f)), {0.13f, 0.13f, 0.13f}, DC_RED, lowFuel > 0.9f ? false : true);
            b.boxM(M * glm::translate(mat4(1.0f), vec3(1.52f, 1.3f, 1.2f)), {0.07f, 0.16f, 0.07f}, DC_YELLOW, true);
            b.textCentered("FUEL PORT", truckWorld({1.4f, 1.62f, 1.2f}), rt, vec3(0, 1, 0), 0.0085f, DC_ORANGE, true);
            b.boxM(M * glm::translate(mat4(1.0f), vec3(-1.52f, 1.3f, 1.2f)), {0.13f, 0.13f, 0.13f}, DC_GREEN, truck_.hp < 25.0f);
            b.boxM(M * glm::translate(mat4(1.0f), vec3(-1.52f, 1.3f, 1.2f)), {0.07f, 0.16f, 0.025f}, DC_WHITE, true);
            b.boxM(M * glm::translate(mat4(1.0f), vec3(-1.52f, 1.3f, 1.2f)), {0.16f, 0.07f, 0.025f}, DC_WHITE, true);
            b.textCentered("HULL KIT", truckWorld({-1.4f, 1.62f, 1.2f}), rt, vec3(0, 1, 0), 0.0085f, DC_GREEN, true);
            // the weapon rack on the left rail
            b.boxM(M * glm::translate(mat4(1.0f), vec3(-1.62f, 1.55f, 2.1f)), {0.03f, 0.5f, 0.9f}, DC_WOOD_DARK, false);
            b.textCentered("WEAPON RACK", truckWorld({-1.55f, 2.2f, 2.1f}), rt, vec3(0, 1, 0), 0.0085f, DC_YELLOW, true);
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

    std::vector<std::string> hud(const vec3& head) const override {
        char s[96];
        std::vector<std::string> l = {"WRIST SCANNER"};
        std::snprintf(s, sizeof s, "HP %d  HULL %d  $%d", (int)std::max(0.0f, hp_), (int)std::lround(truck_.hp), cash_);
        l.push_back(s);
        std::snprintf(s, sizeof s, "FUEL %d%%  %d KMH", (int)std::lround(100.0f * truck_.fuel / tankMax()), (int)std::lround(std::fabs(truck_.v) * 3.6f));
        l.push_back(s);
        std::snprintf(s, sizeof s, "AMMO %d  LOOT $%d  KITS %d", ammo_, loot_, meds_);
        l.push_back(s);
        // scanner: the closest threat, as a bearing from the truck's nose
        const Enemy* best = nullptr;
        float bd = 1e9f;
        for (const Enemy& e : enemies_) if (e.alive && e.aggro) { const float d = glm::length(e.pos - head); if (d < bd) { bd = d; best = &e; } }
        if (boss_.active && !boss_.dead) {
            const vec3 d = boss_.pos - head;
            const float rel = wrapAngle(std::atan2(d.x, d.z) - (truck_.yaw + kPi));
            std::snprintf(s, sizeof s, "BOSS %dM %s", (int)glm::length(d), bearing(rel));
            l.push_back(s);
        } else if (best) {
            const vec3 d = best->pos - head;
            const float rel = wrapAngle(std::atan2(d.x, d.z) - (truck_.yaw + kPi));
            std::snprintf(s, sizeof s, "CONTACT %dM %s", (int)bd, bearing(rel));
            l.push_back(s);
        } else l.push_back("NO CONTACTS");
        if (raid_.stage >= 1) {
            int nodes = 0; for (int i = 0; i < 3; ++i) nodes += raid_.nodeAlive[i] ? 1 : 0;
            if (boss_.active && boss_.kind == BK_OVERMIND) l.push_back("KILL THE OVERMIND");
            else if (!raid_.unlocked[0]) { std::snprintf(s, sizeof s, "DESTROY NODES: %d LEFT", nodes); l.push_back(s); }
            else if (!raid_.unlocked[1]) l.push_back(raid_.keyDropped ? "USE THE KEYCARD AT DOOR B" : "KILL THE WARDEN: KEYCARD");
            else if (!raid_.unlocked[2]) l.push_back("CLEAR LAB, USE CONSOLE");
            else l.push_back("ENTER THE CORE");
        } else {
            std::snprintf(s, sizeof s, "AREA 51 IN %.1f KM", std::max(0.0f, (truck_.z - info_.areaZ) / 1000.0f));
            l.push_back(s);
        }
        return l;
    }
    static const char* bearing(float rel) {   // rel: 0 = straight ahead of the truck, positive = to its left
        const float a = std::fabs(rel);
        if (a < 0.4f) return "AHEAD";
        if (a > 2.5f) return "BEHIND";
        return rel > 0 ? "LEFT" : "RIGHT";
    }

    void lighting(const vec3& eye, float time, SceneFrame& s) const override {
        const float p = std::clamp(-local(eye).z / 2400.0f, 0.0f, 1.0f);
        // bright morning in town, orange dusk around the middle, a dark night near Area 51
        const glm::vec3 day(0.66f, 0.76f, 0.86f), dusk(0.82f, 0.45f, 0.28f), night(0.015f, 0.02f, 0.05f);
        glm::vec3 sky;
        float dark;
        if (p < 0.4f) { const float t = smooth01(p / 0.4f); sky = glm::mix(day, dusk, t); dark = 0.03f * t; }
        else { const float t = smooth01((p - 0.4f) / 0.4f); sky = glm::mix(dusk, night, t); dark = 0.03f + 0.17f * t; }
        // weather: dust storms (thick brown air) and eerie green alien fog
        const float st = stormAt(p), fg = fogAt(p);
        sky = glm::mix(sky, glm::vec3(0.55f, 0.40f, 0.25f) * (1.0f - 0.55f * smooth01((p - 0.4f) / 0.4f)), st);
        sky = glm::mix(sky, glm::vec3(0.10f, 0.28f, 0.20f), fg * 0.85f);
        dark += 0.10f * st + 0.08f * fg;
        const int room = roomOf(eye);
        if (room >= 2) {   // inside the complex: dim, cold and full of red alarm light
            sky = room == 2 ? glm::vec3(0.02f, 0.02f, 0.03f) : room == 3 ? glm::vec3(0.01f, 0.03f, 0.02f) : glm::vec3(0.04f, 0.0f, 0.02f);
            dark = room == 4 ? 0.11f : 0.09f;
        }
        s.clear = glm::vec4(sky, 1);
        s.dark = dark;
        const float night01 = std::max(smooth01((p - 0.3f) / 0.4f), room >= 2 ? 1.0f : 0.0f);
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
    static float bump(float p, float a, float b) { return smooth01((p - a) / 0.03f) * (1.0f - smooth01((p - b) / 0.03f)); }
    static float stormAt(float p) { return std::max(bump(p, 0.10f, 0.20f), bump(p, 0.52f, 0.62f)); }
    static float fogAt(float p) { return std::max(bump(p, 0.30f, 0.45f), bump(p, 0.70f, 0.82f)); }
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
        g.b.setTransform(glm::mat4(1.0f));
        if (truck_.z < -2200.0f) {
            const RaidInfo& R = info_.raid;
            const vec3 dp[3] = {R.doorA, R.doorB, R.doorC};
            const float hw[3] = {3.2f, 3.2f, 4.0f};
            for (int i = 0; i < 3; ++i) if (raid_.door[i] < 0.9f) g.collider(O_ + dp[i] + vec3(0, 6.0f, 0), {hw[i], 6.0f, 0.7f});
        }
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
        if (std::fabs(v) > 0.01f || grab_ >= 0 || std::fabs(truck_.wheel) > 0.01f || doorsDirty_) truckMoved_ = true;
        if (std::fabs(v) > 0.01f || doorsDirty_) { rebuildTruck(false); doorsDirty_ = false; }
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
        e.hp = kind == E_ZOMBIE ? 40.0f : kind == E_RUNNER ? 28.0f : kind == E_LEAPER ? 36.0f : kind == E_ALIEN ? 60.0f : 220.0f;
        e.shoot = rng_.range(1.0f, 3.0f);
        enemies_.push_back(e);
    }
    int pickKind(float prog, bool aliens) {
        const float r = rng_.f();
        if (aliens) return (prog > 0.7f && r < 0.18f) ? E_BRUTE : (r < 0.8f ? E_ALIEN : E_ZOMBIE);
        if (prog > 0.1f && r < 0.2f) return E_LEAPER;
        if (prog > 0.35f && r > 0.8f) return E_ALIEN;
        return r < 0.4f ? E_RUNNER : E_ZOMBIE;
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
            c.sfx(e.kind >= E_ALIEN || e.kind == E_LEAPER ? SND_SHRIEK : SND_GROWL, e.pos, 0.6f);
            cash_ += e.kind == E_ZOMBIE ? 4 : e.kind == E_RUNNER ? 6 : e.kind == E_LEAPER ? 8 : e.kind == E_ALIEN ? 12 : 40;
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
            const float aggroR = e.kind == E_RUNNER ? 34.0f : e.kind == E_LEAPER ? 60.0f : e.kind >= E_ALIEN ? 46.0f : 26.0f;
            const int er = roomOf(e.pos), pr = roomOf(tgt);
            if (er != 0 && er != pr && !(std::abs(er - pr) == 1 && raid_.door[std::min(er, pr) - 1] > 0.8f)) { e.phase += dt * 1.0f; if (e.aggro && e.poi != -5 && e.poi != -7) e.aggro = false; if (e.poi == -5 || e.poi == -7) continue; }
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
            e.roarT -= dt;
            if (e.roarT <= 0) { e.roarT = rng_.range(5.0f, 11.0f); c.sfx(e.kind >= E_ALIEN ? SND_ROAR : (e.kind == E_LEAPER ? SND_SKITTER : SND_GROWL), e.pos, 0.55f, e.kind == E_BRUTE ? 0.6f : 1.0f); }
            if (e.kind == E_LEAPER && e.leapT > 0) {   // in the air
                e.leapT -= dt;
                const float u = std::clamp(1.0f - e.leapT / 0.85f, 0.0f, 1.0f);
                e.pos = glm::mix(e.leapFrom, e.leapTo, u) + vec3(0, 3.0f * std::sin(u * kPi), 0);
                e.yaw = std::atan2(e.leapTo.x - e.leapFrom.x, e.leapTo.z - e.leapFrom.z);
                if (e.leapT <= 0) {
                    e.pos = e.leapTo;
                    if (onTruck(e.pos + vec3(0, 0.1f, 0))) { e.boarded = true; hullHit(c, 4.0f, e.pos); c.sfx(SND_THUD, e.pos, 0.8f); }
                    if (glm::length(vec3(e.pos.x - c.head.x, 0, e.pos.z - c.head.z)) < 1.8f && c.head.y - e.pos.y < 2.2f) hurtPlayer(c, 12.0f, e.pos);
                }
                continue;
            }
            if (e.kind == E_LEAPER) {
                e.leapCd -= dt;
                if (!e.boarded && e.leapCd <= 0 && d > 4.5f && d < 17.0f) {
                    e.leapCd = rng_.range(2.8f, 4.6f);
                    e.leapT = 0.85f;
                    e.leapFrom = e.pos;
                    vec3 land = c.head + heading() * truck_.v * 0.85f * (riding_ ? 1.0f : 0.0f);
                    land.y = riding_ ? groundY + 1.05f : groundY;
                    e.leapTo = land + vec3(rng_.range(-0.6f, 0.6f), 0, rng_.range(-0.6f, 0.6f)) * (riding_ ? 1.0f : 0.0f);
                    c.sfx(SND_SHRIEK, e.pos, 0.7f, 1.2f);
                    continue;
                }
            }
            float speed = e.kind == E_ZOMBIE ? 1.9f : e.kind == E_RUNNER ? 4.6f : e.kind == E_LEAPER ? 6.5f : e.kind == E_ALIEN ? 3.2f : 2.6f;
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
                    { Plasma pl; pl.p = o; pl.v = glm::normalize(aim - o) * 15.0f; pl.life = 4.0f; pl.dmg = e.kind == E_BRUTE ? 22.0f : 14.0f; pl.tdmg = 5.0f; plasma_.push_back(pl); }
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
                if (nearSide && std::fabs(truck_.v) < 1.5f && e.kind <= E_LEAPER && nl.z > -0.5f) {
                    e.board += dt;
                    if (e.board > 1.6f) { e.boarded = true; e.board = 0; c.sfx(SND_THUD, e.pos, 0.6f); }
                } else e.board = std::max(0.0f, e.board - dt);
                np.y = groundY;
                confine(np, e.pos);
                e.pos = np;
            }
            e.phase += dt * (e.kind == E_RUNNER ? 9.0f : 5.0f);
            // melee
            const float ey = e.boarded ? groundY + 1.05f : groundY;
            if (e.kind <= E_LEAPER || e.kind == E_BRUTE) {
                const float reach = e.kind == E_BRUTE ? 2.0f : 1.35f;
                if (d < reach && c.head.y - ey < 1.5f && e.atk <= 0) {
                    e.atk = e.kind == E_RUNNER ? 0.8f : 1.1f;
                    hurtPlayer(c, e.kind == E_RUNNER ? 7.0f : e.kind == E_LEAPER ? 10.0f : e.kind == E_BRUTE ? 22.0f : 9.0f, e.pos);
                    if (e.boarded) hullHit(c, 2.0f, e.pos);
                    c.sfx(SND_SLAP, e.pos, 0.7f);
                }
            }
        }
    }

    void plasmas(ModeCtx& c) {
        for (Plasma& p : plasma_) {
            if (p.grav) p.v.y -= 9.8f * c.dt;
            const vec3 np = p.p + p.v * c.dt;
            p.life -= c.dt;
            CastHit h;
            const vec3 tl = vec3(glm::inverse(truckM()) * glm::vec4(np, 1.0f));
            const bool onTruckHull = std::fabs(tl.x) < 2.1f && tl.z > -9.4f && tl.z < 9.8f && tl.y > 0.2f && tl.y < 4.6f;
            bool hit = false;
            if (onTruckHull) { hit = true; hullHit(c, p.tdmg, np); }
            else if (c.world && c.world->sphereCast(p.p, 0.1f, glm::normalize(p.v), glm::length(p.v) * c.dt, h)) { hit = true; c.gore->splat(h.point, h.normal, 0.3f, false); }
            else if (np.y < O_.y + 0.05f) hit = true;
            const bool direct = glm::length(np - (c.head + vec3(0, -0.15f, 0))) < 0.55f;
            if (direct) { p.life = 0; hurtPlayer(c, p.dmg, p.p); }
            else if (hit) {
                p.life = 0;
                if (p.kind != 0 || p.r > 1.0f) explode(c, np, p.r, p.dmg, false);
                else booms_.push_back({np, 0.0f, 1.0f, DC_SLIME});
            }
            p.p = np;
        }
        plasma_.erase(std::remove_if(plasma_.begin(), plasma_.end(), [](const Plasma& p) { return p.life <= 0; }), plasma_.end());
    }

    // ---- truck damage and repair ----
    void hullHit(ModeCtx& c, float dmg, const vec3& at) {
        const float was = truck_.hp;
        truck_.hp = std::max(0.0f, truck_.hp - dmg * (1.0f - 0.1f * armLv_));
        c.sfx(SND_CLANG, at, 0.8f, 0.9f + 0.2f * rng_.f());
        shake_ = std::max(shake_, std::min(0.6f, dmg * 0.03f));
        if (riding_) c.haptic(-1, std::min(0.8f, dmg * 0.04f));
        if (was > 0 && truck_.hp <= 0) { pop(truckWorld({0, 3.4f, 0}), "HULL BREACHED - ENGINE DEAD", DC_RED); c.sfxUi(SND_ALARM, 0.7f); }
        else if (was > 25 && truck_.hp <= 25) pop(truckWorld({0, 3.4f, 0}), "HULL CRITICAL", DC_ORANGE);
    }

    // fuel cans and repair kits are real objects: hold one at the truck's fuel port or hull socket
    vec3 fuelPort() const { return truckWorld({1.52f, 1.3f, 1.2f}); }
    vec3 hullSocket() const { return truckWorld({-1.52f, 1.3f, 1.2f}); }
    void supplies(ModeCtx& c) {
        bool pouring[2] = {false, false};
        for (Item& it : c.items->items()) {
            if (it.gone || it.heldBy < 0) continue;
            if (it.kind == I_FUELCAN && glm::length(it.pos - fuelPort()) < 0.55f) {
                pouring[0] = true;
                pourT_[0] += c.dt;
                if (std::fmod(pourT_[0], 0.3f) < c.dt) c.sfx(SND_GURGLE, fuelPort(), 0.4f, 1.3f);
                c.haptic(it.heldBy, 0.12f);
                if (pourT_[0] > 1.6f) {
                    pourT_[0] = 0; it.gone = true;
                    truck_.fuel = std::min(tankMax(), truck_.fuel + 0.4f * tankMax());
                    pop(fuelPort() + vec3(0, 0.6f, 0), "FUEL +40%", DC_ORANGE);
                    c.sfx(SND_COIN, fuelPort(), 0.6f);
                    c.prog->quest(Q_ROAD_FUEL);
                }
            }
            if (it.kind == I_REPAIR && glm::length(it.pos - hullSocket()) < 0.55f) {
                pouring[1] = true;
                pourT_[1] += c.dt;
                if (std::fmod(pourT_[1], 0.25f) < c.dt) c.sfx(SND_CLANG, hullSocket(), 0.3f, 1.8f);
                c.haptic(it.heldBy, 0.12f);
                if (pourT_[1] > 1.6f) {
                    pourT_[1] = 0; it.gone = true;
                    truck_.hp = std::min(100.0f, truck_.hp + 45.0f);
                    pop(hullSocket() + vec3(0, 0.6f, 0), "HULL +45", DC_GREEN);
                    c.sfx(SND_COIN, hullSocket(), 0.6f);
                }
            }
        }
        if (!pouring[0]) pourT_[0] = 0;
        if (!pouring[1]) pourT_[1] = 0;
        // mercy: never be stranded with nothing to fix or fill the truck with
        const bool inT = inTown(info_, truck_.x, truck_.z);
        bool haveFuel = false, haveKit = false;
        for (const Item& it : c.items->items()) { if (it.gone) continue; haveFuel |= it.kind == I_FUELCAN; haveKit |= it.kind == I_REPAIR; }
        const bool stuck = !inT && ((truck_.fuel <= 0 && !haveFuel) || (truck_.hp <= 0 && !haveKit));
        if (stuck) {
            mercyT_ += c.dt;
            if (mercyT_ > 25.0f) {
                mercyT_ = 0;
                if (truck_.hp <= 0 && !haveKit) { c.items->spawn(I_REPAIR, truckWorld({1.0f, 1.6f, 1.6f})); pop(truckWorld({0, 3.4f, 0}), "SPARE REPAIR KIT UNDER THE SEAT", DC_GREEN); }
                else { c.items->spawn(I_FUELCAN, truckWorld({1.0f, 1.6f, 1.6f})); pop(truckWorld({0, 3.4f, 0}), "A SPARE FUEL CAN ROLLS OUT", DC_ORANGE); }
            }
        } else mercyT_ = 0;
    }

    // footsteps on the metal deck, rattling with the truck
    void footsteps(ModeCtx& c) {
        const vec3 l = vec3(glm::inverse(truckM()) * glm::vec4(c.head, 1.0f));
        if (riding_) {
            stepDist_ += glm::length(vec3(l.x - lastHeadL_.x, 0, l.z - lastHeadL_.z));
            if (stepDist_ > 0.75f) { stepDist_ = 0; c.sfx(SND_CLANG, c.head - vec3(0, 1.4f, 0), 0.22f, 1.3f + 0.2f * rng_.f()); }
        }
        lastHeadL_ = l;
    }

    // ---- heavy weapons on the truck ----
    vec3 mountPivot(const Mount& m) const { return truckWorld(m.local); }
    vec3 mountAim(const Mount& m) const { return glm::normalize(rotY(m.aim, truck_.yaw)); }
    void mounts(ModeCtx& c) {
        const float dt = c.dt;
        for (Mount& m : mounts_) {
            m.cd = std::max(0.0f, m.cd - dt);
            const vec3 pv = mountPivot(m), aim = mountAim(m);
            const vec3 handle = pv - aim * 0.55f;
            if (m.grab >= 0) {
                const HandIn& hd = c.hands[m.grab];
                if (!hd.gripping() || glm::length(hd.pos - pv) > 1.1f) { m.grab = -1; m.charge = 0; }
            }
            if (m.grab < 0) {
                for (int h = 0; h < 2; ++h) {
                    if (!c.hands[h].gripping() || c.items->held(h) || h == grab_) continue;
                    bool taken = false;
                    for (const Mount& o : mounts_) taken |= (&o != &m && o.grab == h);
                    if (taken) continue;
                    if (glm::length(c.hands[h].pos - handle) < 0.32f) { m.grab = h; c.sfx(SND_CLICK, pv, 0.7f, 0.7f); c.haptic(h, 0.3f); break; }
                }
            }
            if (m.grab < 0) { m.charge = std::max(0.0f, m.charge - dt); continue; }
            const HandIn& hd = c.hands[m.grab];
            vec3 a = pv - hd.pos;
            if (glm::length(a) > 0.05f) {
                a = glm::normalize(a);
                a.y = std::max(a.y, -0.3f);
                m.aim = glm::normalize(rotY(glm::normalize(a), -truck_.yaw));
            }
            const vec3 ax = mountAim(m), tip = pv + ax * 1.2f;
            const bool trig = hd.shooting();
            m.charge = trig ? std::min(1.0f, m.charge + dt * 1.6f) : std::max(0.0f, m.charge - dt * 2.0f);
            if (!trig) continue;
            switch (m.kind) {
            case roadfx::M_RAIL:
                if (m.cd > 0) break;
                if (cells_ < 5) { m.cd = 0.4f; c.sfx(SND_EMPTY, pv, 0.8f); break; }
                cells_ -= 5; m.cd = 1.3f;
                fireRail(c, pv + ax * 1.5f, ax);
                c.haptic(m.grab, 1.0f); shake_ = std::max(shake_, 0.35f);
                break;
            case roadfx::M_FLAK:
                if (m.cd > 0) break;
                if (shells_ < 1) { m.cd = 0.4f; c.sfx(SND_EMPTY, pv, 0.8f); break; }
                --shells_; m.cd = 0.45f;
                shots_.push_back({tip, ax * 72.0f, 0, 1.5f});
                c.sfx(SND_SHOTGUN, pv, 1.0f, 0.65f); c.haptic(m.grab, 0.8f); shake_ = std::max(shake_, 0.2f);
                break;
            case roadfx::M_ROCKET:
                if (m.cd > 0) break;
                if (rockets_ < 1) { m.cd = 0.4f; c.sfx(SND_EMPTY, pv, 0.8f); break; }
                --rockets_; m.cd = 1.3f;
                shots_.push_back({tip, ax * 46.0f, 1, 3.2f});
                c.sfx(SND_STUN, pv, 1.0f, 0.5f); c.sfx(SND_SHOTGUN, pv, 0.6f, 0.45f); c.haptic(m.grab, 1.0f); shake_ = std::max(shake_, 0.3f);
                break;
            case roadfx::M_ARC:
                fireArc(c, m, pv + ax * 0.95f, ax);
                break;
            }
        }
    }
    void fireRail(ModeCtx& c, const vec3& o, const vec3& d) {
        float len = 140.0f;
        CastHit wh;
        if (c.world && c.world->sphereCast(o, 0.0f, d, len, wh) && wh.distance > 0.3f) len = wh.distance;
        tracers_.push_back({o, o + d * len, 0.35f, 0.07f, DC_CYAN});
        tracers_.push_back({o, o + d * len, 0.35f, 0.025f, DC_WHITE});
        c.sfx(SND_SHOTGUN, o, 1.0f, 0.5f); c.sfx(SND_STUN, o, 1.0f, 0.4f);
        for (Enemy& e : enemies_) {
            if (!e.alive) continue;
            const vec3 oc = e.pos + vec3(0, 1.0f, 0) - o;
            const float t = glm::dot(oc, d);
            if (t < 0 || t > len || glm::length(oc - d * t) > 1.1f) continue;
            e.aggro = true;
            hurtEnemy(c, e, 180.0f, d);
        }
        bossRay(c, o, d, len, 180.0f);
        for (Enemy& e : enemies_) if (e.alive && glm::length(e.pos - c.head) < 60.0f) e.aggro = true;
    }
    void fireArc(ModeCtx& c, Mount& m, const vec3& o, const vec3& d) {
        if (cells_ <= 0) { if (m.cd <= 0) { m.cd = 0.5f; c.sfx(SND_EMPTY, o, 0.8f); } return; }
        arcCells_ += c.dt * 7.0f;
        while (arcCells_ >= 1.0f) { arcCells_ -= 1.0f; cells_ = std::max(0, cells_ - 1); }
        std::vector<Enemy*> tg;
        for (Enemy& e : enemies_) {
            if (!e.alive) continue;
            const vec3 to = e.pos + vec3(0, 1.0f, 0) - o;
            const float dist = glm::length(to);
            if (dist < 1.0f || dist > 30.0f || glm::dot(to / dist, d) < 0.8f) continue;
            tg.push_back(&e);
        }
        std::sort(tg.begin(), tg.end(), [&](Enemy* a, Enemy* b) { return glm::length(a->pos - o) < glm::length(b->pos - o); });
        if (tg.size() > 4) tg.resize(4);
        vec3 from = o;
        auto bolt = [&](const vec3& a, const vec3& b) {
            vec3 prev = a;
            for (int i = 1; i <= 6; ++i) {
                vec3 q = glm::mix(a, b, i / 6.0f) + (i < 6 ? rng_.unit() * 0.25f : vec3(0));
                tracers_.push_back({prev, q, 0.06f, 0.012f, i % 2 ? DC_MINT : DC_VIOLET});
                prev = q;
            }
        };
        for (Enemy* e : tg) {
            const vec3 to = e->pos + vec3(0, 1.0f, 0);
            bolt(from, to);
            from = to;
            e->aggro = true;
            e->hp -= 0.0f;
            hurtEnemy(c, *e, 42.0f * c.dt, d);
            e->flash = 0.0f;
        }
        const float bt = bossRay(c, o, d, 40.0f, 34.0f * c.dt);
        if (tg.empty() && bt < 0) bolt(o, o + d * 8.0f);
        else if (bt > 0) bolt(o, o + d * bt);
        if (m.cd <= 0) { m.cd = 0.13f; c.sfx(SND_STUN, o, 0.5f, 1.1f + 0.2f * rng_.f()); c.haptic(m.grab, 0.4f); }
    }

    // flak shells and rockets
    void explode(ModeCtx& c, const vec3& at, float radius, float dmg, bool own) {
        booms_.push_back({at, 0.0f, radius, own ? DC_ORANGE : DC_SLIME});
        c.sfx(SND_CRACK, at, 1.0f, 0.5f);
        c.sfx(SND_THUD, at, 1.0f, 0.5f);
        if (glm::length(at - c.head) < 40.0f) shake_ = std::max(shake_, std::min(0.7f, radius * 0.1f));
        if (own) {
            for (Enemy& e : enemies_) {
                if (!e.alive) continue;
                const float d = glm::length(e.pos + vec3(0, 0.9f, 0) - at);
                if (d < radius) { e.aggro = true; hurtEnemy(c, e, dmg * (1.0f - 0.6f * d / radius), e.pos - at + vec3(0, 0.3f, 0)); }
            }
            bossBlast(c, at, radius, dmg);
        } else {
            const float d = glm::length(c.head - at);
            if (d < radius) hurtPlayer(c, dmg * (1.0f - d / radius), at);
        }
    }
    void shots(ModeCtx& c) {
        for (Shot& sh : shots_) {
            const vec3 np = sh.p + sh.v * c.dt;
            sh.life -= c.dt;
            bool boom = sh.life <= 0;
            const vec3 dir = glm::normalize(sh.v);
            CastHit h;
            const vec3 tl = vec3(glm::inverse(truckM()) * glm::vec4(sh.p, 1.0f));
            const bool nearTruck = std::fabs(tl.x) < 3.0f && tl.z > -10.0f && tl.z < 11.0f && tl.y < 5.0f;
            if (!nearTruck && c.world && c.world->sphereCast(sh.p, 0.05f, dir, glm::length(sh.v) * c.dt, h)) boom = true;
            if (np.y < O_.y + 0.05f) boom = true;
            for (const Enemy& e : enemies_) if (e.alive && glm::length(e.pos + vec3(0, 1.0f, 0) - np) < 1.3f) boom = true;
            if (bossTouch(np)) boom = true;
            if (sh.kind == 0 && !boom) {   // flak airbursts when something is close
                for (const Enemy& e : enemies_) if (e.alive && glm::length(e.pos + vec3(0, 1.0f, 0) - np) < 3.2f) boom = true;
            }
            tracers_.push_back({sh.p, np, 0.05f, sh.kind == 1 ? 0.05f : 0.02f, sh.kind == 1 ? DC_ORANGE : DC_YELLOW});
            sh.p = np;
            if (boom) { explode(c, sh.p, sh.kind == 1 ? 6.5f : 4.5f, sh.kind == 1 ? 210.0f : 55.0f, true); sh.life = -1; }
        }
        shots_.erase(std::remove_if(shots_.begin(), shots_.end(), [](const Shot& s2) { return s2.life < 0; }), shots_.end());
        for (Boom& b : booms_) b.t += c.dt;
        booms_.erase(std::remove_if(booms_.begin(), booms_.end(), [](const Boom& b) { return b.t > 0.5f; }), booms_.end());
    }

    // ---- road bosses ----
    static float bossBaseHp(int k) { return k == BK_WALKER ? 1800.0f : k == BK_WORM ? 2600.0f : k == BK_BEAST ? 3400.0f : 4600.0f; }
    static const char* bossName(int k) { return k == BK_WALKER ? "IRON WALKER" : k == BK_WORM ? "SAND LEVIATHAN" : k == BK_BEAST ? "SIEGE BEAST" : "THE OVERMIND"; }
    void spawnBoss(ModeCtx& c, int k) {
        boss_ = Boss();
        boss_.kind = k;
        boss_.active = true;
        boss_.maxHp = boss_.hp = bossBaseHp(k) * (1.0f + 0.3f * (party_ - 1));
        const vec3 T = O_ + vec3(truck_.x, 0, truck_.z), hd = heading();
        const vec3 right(hd.z, 0, -hd.x);
        bossSide_ = rng_.chance(0.5f) ? 1.0f : -1.0f;
        boss_.pos = T + hd * 70.0f + right * bossSide_ * 40.0f;
        boss_.pos.y = O_.y;
        if (k == BK_OVERMIND) boss_.pos = O_ + info_.raid.coreCentre;
        boss_.atk = 3.0f;
        banner_ = 4.0f; bannerLine_ = std::string("BOSS: ") + bossName(k); bannerSub_ = k == BK_WALKER ? "SHOOT THE REACTOR IN ITS CHEST" : k == BK_WORM ? "AIM FOR THE GLOWING THROAT" : k == BK_BEAST ? "BURST THE GLOWING SACS ON ITS BACK" : "BREAK ITS EYE. DUCK THE BEAMS.";
        c.sfxUi(SND_ALARM, 0.6f);
        c.sfx(SND_ROAR, boss_.pos, 1.0f, 0.4f);
        c.music(MUS_CHASE); musicState_ = 2;
    }
    // sphere description of the boss: weak point(s) and a body
    void bossSpheres(std::vector<std::pair<vec3, float>>& weak, vec3& body, float& bodyR, float& weakMul, float& bodyMul) const {
        const Boss& B = boss_;
        weak.clear();
        if (B.kind == BK_WALKER) {
            weak.push_back({B.pos + rotY({0, 10.9f, 1.95f}, B.yaw), 1.5f});
            body = B.pos + vec3(0, 8.0f, 0); bodyR = 6.5f;
            weakMul = 0.25f + 0.75f * B.aux; bodyMul = 0.12f;
        } else if (B.kind == BK_WORM) {
            const vec3 head = roadfx::leviathanHead(B.pos, B.yaw, B.t, B.aux2);
            const vec3 fw(std::sin(B.yaw), 0, std::cos(B.yaw));
            weak.push_back({head + fw * 2.6f, 2.0f});
            body = head; bodyR = 4.2f; weakMul = 1.0f; bodyMul = 0.2f;
        } else if (B.kind == BK_OVERMIND) {
            weak.push_back({B.pos + vec3(0, 0.3f, 4.4f), 2.0f});
            body = B.pos; bodyR = 5.0f; weakMul = raid_.addsT < 0 ? 1.0f : 1.0f; bodyMul = 0.08f;
            int adds = 0;
            for (const Enemy& e : enemies_) if (e.alive && e.poi == -7) ++adds;
            if (adds >= 4) weakMul = 0.25f;
        } else {
            weak.push_back({B.pos + rotY({1.5f, 7.6f, -2.6f}, B.yaw), 1.5f});
            weak.push_back({B.pos + rotY({-1.5f, 7.6f, -2.6f}, B.yaw), 1.5f});
            body = B.pos + vec3(0, 5.5f, 0); bodyR = 5.8f; weakMul = 1.0f; bodyMul = 0.15f;
        }
    }
    void damageBoss(ModeCtx& c, float dmg, const vec3& at) {
        boss_.hp -= dmg;
        boss_.flash = 0.12f;
        c.gore->blood(at, vec3(0, 1, 0), 4, 4.0f, 1.0f);
        if (boss_.hp <= 0 && !boss_.dead) killBoss(c);
    }
    // a ray: returns the distance along it if the boss was hit (and applies `dmg`), else -1
    float bossRay(ModeCtx& c, const vec3& o, const vec3& d, float maxLen, float dmg) {
        { const float nt = nodeRay(c, o, d, maxLen, dmg * 0.8f); if (nt >= 0) return nt; }
        if (!boss_.active || boss_.dead) return -1.0f;
        std::vector<std::pair<vec3, float>> weak; vec3 body; float br, wm, bm;
        bossSpheres(weak, body, br, wm, bm);
        auto hit = [&](const vec3& ctr, float r) { const vec3 oc = ctr - o; const float t = glm::dot(oc, d); if (t < 0 || t > maxLen) return -1.0f; const float dd = glm::length(oc - d * t); return dd < r ? t - std::sqrt(std::max(0.0f, r * r - dd * dd)) : -1.0f; };
        float best = -1.0f, mul = 0;
        for (const auto& w : weak) { const float t = hit(w.first, w.second); if (t >= 0 && (best < 0 || t < best)) { best = t; mul = wm; } }
        const float tb = hit(body, br);
        if (tb >= 0 && (best < 0 || tb < best - 0.5f)) { best = tb; mul = bm; }
        if (best < 0) return -1.0f;
        if (mul == wm) c.sfxUi(SND_HITMARK, 0.7f, 1.4f);
        damageBoss(c, dmg * mul, o + d * best);
        return std::max(0.01f, best);
    }
    bool bossTouch(const vec3& p) const {
        if (!boss_.active || boss_.dead) return false;
        std::vector<std::pair<vec3, float>> weak; vec3 body; float br, wm, bm;
        bossSpheres(weak, body, br, wm, bm);
        for (const auto& w : weak) if (glm::length(p - w.first) < w.second) return true;
        return glm::length(p - body) < br * 0.9f;
    }
    void bossBlast(ModeCtx& c, const vec3& at, float radius, float dmg) {
        nodeBlast(c, at, radius, dmg);
        if (!boss_.active || boss_.dead) return;
        std::vector<std::pair<vec3, float>> weak; vec3 body; float br, wm, bm;
        bossSpheres(weak, body, br, wm, bm);
        float best = 0;
        for (const auto& w : weak) { const float d = glm::length(at - w.first) - w.second; if (d < radius) best = std::max(best, dmg * wm * (1.0f - std::max(0.0f, d) / radius * 0.5f)); }
        const float db = glm::length(at - body) - br;
        if (db < radius) best = std::max(best, dmg * bm * (1.0f - std::max(0.0f, db) / radius * 0.5f));
        if (best > 0) { if (best > dmg * 0.4f) c.sfxUi(SND_HITMARK, 0.7f, 1.4f); damageBoss(c, best, at); }
    }
    void killBoss(ModeCtx& c) {
        boss_.dead = true;
        boss_.aux2 = 0;
        boss_.atk = 0;
        ++bossKills_;
        c.sfx(SND_ROAR, boss_.pos + vec3(0, 6, 0), 1.0f, 0.3f);
        for (int i = 0; i < 6; ++i) booms_.push_back({boss_.pos + vec3(rng_.range(-4.0f, 4.0f), rng_.range(2.0f, 10.0f), rng_.range(-4.0f, 4.0f)), -0.1f * i, 5.0f, DC_ORANGE});
        banner_ = 4.0f; bannerLine_ = std::string(bossName(boss_.kind)) + " DOWN"; bannerSub_ = "SALVAGE DROPPED ON THE TRUCK";
        cash_ += 150 + 60 * boss_.kind;
        cells_ += 30; shells_ += 10; rockets_ += 3;
        c.items->spawn(I_FUELCAN, truckWorld({0.6f, 1.8f, 1.8f}));
        c.items->spawn(I_REPAIR, truckWorld({-0.6f, 1.8f, 1.8f}));
        pop(c.head + vec3(0, 0.7f, 0), "SALVAGE: CELLS, SHELLS, ROCKETS", DC_YELLOW);
        c.prog->quest(Q_ROAD_KILLS, 5);
    }
    void bosses(ModeCtx& c) {
        static const float trig[BK_COUNT] = {-520.0f, -1250.0f, -1900.0f};
        if (forceBoss_ >= 0) { spawnBoss(c, forceBoss_); forceBoss_ = -1; }
        if (!boss_.active && bossNext_ < BK_COUNT && truck_.z < trig[bossNext_] && !inTown(info_, truck_.x, truck_.z)) { spawnBoss(c, bossNext_); ++bossNext_; }
        if (!boss_.active) return;
        Boss& B = boss_;
        const float dt = c.dt;
        B.t += dt;
        B.flash = std::max(0.0f, B.flash - dt);
        if (B.dead) {
            B.aux2 += dt;
            B.pos.y -= dt * (B.kind == BK_OVERMIND ? 0.4f : 2.0f);
            if (std::fmod(B.aux2, 0.4f) < dt) booms_.push_back({B.pos + vec3(rng_.range(-4.0f, 4.0f), rng_.range(1.0f, 9.0f), rng_.range(-4.0f, 4.0f)), 0.0f, 4.0f, DC_ORANGE});
            if (B.aux2 > 4.0f) { B.active = false; if (B.kind == BK_OVERMIND) win(c); else { c.music(MUS_HUNT); musicState_ = 1; } }
            return;
        }
        const vec3 T = O_ + vec3(truck_.x, 0, truck_.z), hd = heading();
        const vec3 right(hd.z, 0, -hd.x);
        const float spd = std::fabs(truck_.v);
        const bool rage = B.hp < B.maxHp * 0.5f;
        auto chase = [&](const vec3& want, float maxSp) {
            vec3 d = want - B.pos; d.y = 0;
            const float l = glm::length(d);
            if (l > 0.05f) B.pos += d / l * std::min(l, maxSp * dt);
            B.pos.y = O_.y;
        };
        auto face = [&](const vec3& tg) { B.yaw = std::atan2(tg.x - B.pos.x, tg.z - B.pos.z); };
        B.atk -= dt;
        if (B.kind == BK_OVERMIND) { overmind(c); return; }
        if (B.kind == BK_WALKER) {
            chase(T + hd * 10.0f + right * bossSide_ * 27.0f, spd + (rage ? 11.0f : 8.0f));
            face(T);
            B.stride += dt * (2.0f + spd * 0.35f);
            B.aux = 0.5f + 0.5f * std::sin(B.t * 0.7f);
            if (B.atk <= 0) {
                B.atk = rage ? 3.2f : 4.8f;
                const int n = rage ? 5 : 3;
                c.sfx(SND_ALARM, B.pos + vec3(0, 12, 0), 0.7f, 1.5f);
                for (int i = 0; i < n; ++i) {
                    const vec3 from = B.pos + rotY({(i % 2 ? 4.0f : -4.0f), 13.8f, 1.0f}, B.yaw);
                    const vec3 aim = T + vec3(0, 2.0f, 0) + hd * spd * 1.2f + rng_.unit() * 3.0f;
                    Plasma pl; pl.p = from; pl.v = glm::normalize(aim - from) * 26.0f; pl.life = 4.0f; pl.dmg = 30.0f; pl.tdmg = 15.0f; pl.r = 5.0f; pl.kind = 1;
                    plasma_.push_back(pl);
                    c.sfx(SND_STUN, from, 0.8f, 0.6f);
                }
            }
        } else if (B.kind == BK_WORM) {
            B.aux2 = 0.65f + 0.35f * std::sin(B.t * 0.5f);
            if (B.aux == 0 || B.aux == 1) {   // normal: follow and spit
                chase(T + hd * 6.0f + right * bossSide_ * 21.0f, spd + 7.0f);
                face(T);
                if (B.atk <= 0) {
                    B.atk = rage ? 1.9f : 2.8f;
                    const vec3 head = roadfx::leviathanHead(B.pos, B.yaw, B.t, B.aux2), mouth = head + vec3(std::sin(B.yaw), 0, std::cos(B.yaw)) * 2.5f;
                    const vec3 aim = T + vec3(0, 1.8f, 0) + hd * spd * 1.6f;
                    const float tf = 1.5f;
                    Plasma pl; pl.p = mouth; pl.v = (aim - mouth) / tf + vec3(0, 0.5f * 9.8f * tf, 0); pl.life = 3.0f; pl.dmg = 18.0f; pl.tdmg = 9.0f; pl.r = 3.0f; pl.kind = 2; pl.grav = true;
                    plasma_.push_back(pl);
                    c.sfx(SND_GURGLE, mouth, 1.0f, 0.5f);
                }
                lungeT_ += dt;
                if (lungeT_ > (rage ? 6.0f : 9.0f)) { lungeT_ = 0; B.aux = 2; B.stT = 0; B.mark = T + hd * (spd * 1.6f); B.mark.y = O_.y; c.sfx(SND_ROAR, B.pos, 1.0f, 0.5f); }
            } else if (B.aux == 2) {          // telegraph the slam
                B.stT += dt;
                face(B.mark);
                if (B.stT > 1.4f) { B.aux = 3; B.stT = 0; }
            } else {                          // the slam: it dives for the marked spot
                B.stT += dt;
                chase(B.mark - vec3(std::sin(B.yaw), 0, std::cos(B.yaw)) * 3.0f, 30.0f);
                if (B.stT > 0.35f && B.stT - dt <= 0.35f) {
                    booms_.push_back({B.mark + vec3(0, 1, 0), 0, 8.0f, DC_TAN});
                    c.sfx(SND_THUD, B.mark, 1.0f, 0.4f); c.sfx(SND_CRACK, B.mark, 1.0f, 0.5f);
                    shake_ = std::max(shake_, 0.8f);
                    if (glm::length(vec3(T.x - B.mark.x, 0, T.z - B.mark.z)) < 8.0f) { hullHit(c, 28.0f, T); if (riding_) hurtPlayer(c, 10.0f, B.mark); }
                }
                if (B.stT > 1.6f) B.aux = 0;
            }
        } else {   // siege beast
            B.stride += dt * (2.5f + spd * 0.3f + (B.aux == 1 ? 8.0f : 0.0f));
            if (B.aux == 0) {
                chase(T - hd * 6.0f + right * bossSide_ * 17.0f, spd + 9.0f);
                face(T);
                if (B.atk <= 0) {
                    B.atk = rage ? 2.0f : 3.2f;
                    const vec3 from = B.pos + rotY({0, 8.6f, 2.0f}, B.yaw);
                    for (int i = 0; i < (rage ? 3 : 2); ++i) {
                        const vec3 aim = T + vec3(0, 2.0f, 0) + hd * spd * 1.2f + rng_.unit() * 2.5f;
                        Plasma pl; pl.p = from; pl.v = glm::normalize(aim - from) * 24.0f; pl.life = 4.0f; pl.dmg = 20.0f; pl.tdmg = 9.0f; pl.r = 3.5f; pl.kind = 0;
                        plasma_.push_back(pl);
                    }
                    c.sfx(SND_STUN, from, 0.9f, 0.5f);
                }
                lungeT_ += dt;
                if (lungeT_ > (rage ? 6.0f : 8.5f)) { lungeT_ = 0; B.aux = 1; B.stT = 0; c.sfx(SND_ROAR, B.pos, 1.0f, 0.45f); }
            } else if (B.aux == 1) {          // charge the truck
                B.stT += dt;
                chase(T, 26.0f);
                face(T);
                if (glm::length(vec3(T.x - B.pos.x, 0, T.z - B.pos.z)) < 9.0f) {
                    hullHit(c, 26.0f, T + hd * 2.0f);
                    truck_.v *= 0.4f;
                    c.sfx(SND_THUD, B.pos, 1.0f, 0.4f);
                    shake_ = 1.0f;
                    if (riding_) { hurtPlayer(c, 8.0f, B.pos); }
                    B.aux = 2; B.stT = 0;
                } else if (B.stT > 3.0f) { B.aux = 2; B.stT = 0; }
            } else {                          // back off
                B.stT += dt;
                chase(T - hd * 6.0f + right * bossSide_ * 30.0f, 16.0f);
                face(T);
                if (B.stT > 2.2f) B.aux = 0;
            }
        }
        if (B.hp < B.maxHp * 0.5f && B.phase == 0) { B.phase = 1; c.sfx(SND_ROAR, B.pos, 1.0f, 0.5f); banner_ = 2.5f; bannerLine_ = std::string(bossName(B.kind)); bannerSub_ = "ENRAGED"; }
    }
    void drawBoss(DecorBuilder& b, const vec3& eye, float time) const {
        const Boss& B = boss_;
        if (!B.active) return;
        const bool fl = B.flash > 0;
        if (B.kind == BK_OVERMIND) {
            int adds = 0;
            for (const Enemy& e : enemies_) if (e.alive && e.poi == -7) ++adds;
            roadfx::drawOvermind(b, B.pos, B.t, adds >= 4 ? 1.0f : 0.0f, fl, B.phase > 0 ? 1.0f : 0.0f);
        } else if (B.kind == BK_WALKER) roadfx::drawWalker(b, B.pos, B.yaw, B.stride, B.aux, fl, time);
        else if (B.kind == BK_WORM) {
            const float mouth = (B.aux == 2 || B.aux == 3 || B.atk < 0.5f) ? 1.0f : 0.15f;
            roadfx::drawLeviathan(b, B.pos, B.yaw, B.t, B.aux2, mouth, fl, time);
            if (B.aux == 2) {   // a ring on the ground where it will slam
                const float k = std::min(1.0f, B.stT / 1.4f);
                for (int i = 0; i < 16; ++i) {
                    const float a = i * 0.3927f;
                    b.box(B.mark + vec3(std::cos(a), 0.06f, std::sin(a)) * 7.5f, {0.4f, 0.04f, 0.9f}, -a + 1.5708f, k > 0.7f ? DC_NEON_RED : DC_ORANGE, true);
                }
            }
        } else roadfx::drawBeast(b, B.pos, B.yaw, B.stride, B.aux == 1 ? 1.0f : 0.0f, fl, time);
        if (!B.dead) roadfx::drawBar(b, B.pos + vec3(0, B.kind == BK_OVERMIND ? 7.5f : (B.kind == BK_WORM ? 17.0f : 19.0f), 0), eye, std::max(0.0f, B.hp / B.maxHp), bossName(B.kind), DC_RED);
    }


    // ---- the Area 51 raid ----
    int roomOf(const vec3& worldPos) const {   // 0 outside, 1 yard, 2 atrium, 3 lab, 4 core
        const vec3 l = local(worldPos);
        const RaidInfo& R = info_.raid;
        if (l.z > R.yardZ0 || l.z < R.coreZ1 || std::fabs(l.x) > 34.5f) return 0;
        if (l.z > R.yardZ1) return std::fabs(l.x) <= 30.0f ? 1 : 0;
        if (l.z > R.atriumZ1) return 2;
        if (l.z > R.labZ1) return std::fabs(l.x) <= 26.0f ? 3 : 0;
        return 4;
    }
    vec3 doorPos(int i) const { return O_ + (i == 0 ? info_.raid.doorA : i == 1 ? info_.raid.doorB : info_.raid.doorC); }
    float doorHalf(int i) const { return i == 2 ? 4.0f : 3.2f; }
    // keep a walker out of other rooms: it may only cross a door plane through an open door
    void confine(vec3& np, const vec3& prev) const {
        const int rn = roomOf(np), rp = roomOf(prev);
        if (rn == 0 && rp == 0) return;
        if (rn == 0 && rp != 0) { np = prev; return; }
        if (rn != rp && rp != 0) {
            const int lo = std::min(rn, rp);   // the door between rooms lo and lo+1 is door index lo-1
            const int di = lo - 1;
            const bool open = di >= 0 && di < 3 && raid_.door[di] > 0.8f && std::fabs(np.x - doorPos(di).x) < doorHalf(di) - 0.3f;
            if (!open) np = prev;
        }
    }
    void raidWave(ModeCtx& c, int stage) {
        const RaidInfo& R = info_.raid;
        auto spawnAt = [&](int kind, float x, float z, bool elite = false) {
            addEnemy(kind, O_ + vec3(x, 0, z), -5);
            Enemy& e = enemies_.back();
            e.aggro = true;
            if (elite) { e.elite = true; e.hp = 520.0f * (1.0f + 0.2f * (party_ - 1)); }
        };
        const float more = 1.0f + 0.25f * (party_ - 1);
        auto n = [&](int base) { return (int)std::lround(base * more); };
        if (stage == 1) {
            for (int i = 0; i < n(4); ++i) spawnAt(E_ALIEN, rng_.range(-24.0f, 24.0f), rng_.range(R.yardZ1 + 4.0f, R.yardZ0 - 16.0f));
            for (int i = 0; i < n(3); ++i) spawnAt(E_LEAPER, rng_.range(-24.0f, 24.0f), rng_.range(R.yardZ1 + 4.0f, R.yardZ0 - 10.0f));
            for (int i = 0; i < n(2); ++i) spawnAt(E_BRUTE, rng_.range(-20.0f, 20.0f), R.yardZ1 + 6.0f);
            banner_ = 3.5f; bannerLine_ = "AREA 51 YARD"; bannerSub_ = "DESTROY THE THREE POWER NODES TO OPEN CHECKPOINT 1";
        } else if (stage == 2) {
            spawnAt(E_BRUTE, R.wardenAt.x, R.wardenAt.z, true);
            for (int i = 0; i < n(5); ++i) spawnAt(E_ALIEN, rng_.range(-28.0f, 28.0f), rng_.range(R.atriumZ1 + 6.0f, R.yardZ1 - 8.0f));
            for (int i = 0; i < n(4); ++i) spawnAt(E_LEAPER, rng_.range(-28.0f, 28.0f), rng_.range(R.atriumZ1 + 6.0f, R.yardZ1 - 8.0f));
            banner_ = 3.5f; bannerLine_ = "THE ATRIUM"; bannerSub_ = "THE WARDEN HOLDS THE RED KEYCARD. RESTOCK ON THE WEST SIDE.";
        } else if (stage == 3) {
            for (int i = 0; i < n(6); ++i) spawnAt(E_ALIEN, rng_.range(-22.0f, 22.0f), rng_.range(R.labZ1 + 5.0f, R.atriumZ1 - 8.0f));
            for (int i = 0; i < n(6); ++i) spawnAt(E_LEAPER, rng_.range(-22.0f, 22.0f), rng_.range(R.labZ1 + 5.0f, R.atriumZ1 - 8.0f));
            for (int i = 0; i < n(2); ++i) spawnAt(E_BRUTE, rng_.range(-15.0f, 15.0f), R.labZ1 + 8.0f);
            banner_ = 3.5f; bannerLine_ = "THE LAB"; bannerSub_ = "CLEAR IT, THEN USE THE CONSOLE TO OPEN THE CORE";
        } else if (stage == 4) {
            forceBoss_ = BK_OVERMIND;
            raid_.addsT = 6.0f;
        }
        c.sfxUi(SND_ALARM, 0.6f);
    }
    int livingIn(int room) const { int n = 0; for (const Enemy& e : enemies_) if (e.alive && roomOf(e.pos) == room) ++n; return n; }
    void raid(ModeCtx& c) {
        const RaidInfo& R = info_.raid;
        const float dt = c.dt;
        // doors slide
        for (int i = 0; i < 3; ++i) {
            const float target = raid_.unlocked[i] ? 1.0f : 0.0f;
            if (raid_.door[i] != target) { raid_.door[i] = approach(raid_.door[i], target, dt * 0.4f); doorsDirty_ = true; if (std::fmod(runTime(), 0.35f) < dt) c.sfx(SND_CRANK, doorPos(i) + vec3(0, 3, 0), 0.6f, 0.5f); }
        }
        const int room = roomOf(c.head);
        if (room > raid_.stage) {
            raid_.stage = room;
            if (!raid_.waves[room]) { raid_.waves[room] = true; raidWave(c, room); }
        }
        if (raid_.stage >= 1 && !(boss_.active && boss_.kind == BK_OVERMIND && boss_.dead)) {
            raid_.alarmT -= dt;
            if (raid_.alarmT <= 0) { raid_.alarmT = 2.4f; c.sfx(SND_ALARM, O_ + vec3(0, 8, R.yardZ0 - 10.0f), 0.55f, 0.8f); c.sfx(SND_ALARM, c.head + vec3(0, 3, 0), 0.25f, 0.8f); }
        }
        // the warden's keycard
        if (!raid_.keyDropped) {
            bool any = false, alive = false;
            for (const Enemy& e : enemies_) if (e.elite) { any = true; if (e.alive) alive = true; }
            if (any && !alive) { raid_.keyDropped = true; raid_.wardenDown = true; for (const Enemy& e : enemies_) if (e.elite) c.items->spawn(I_KEY_RED, e.pos + vec3(0, 1.2f, 0), vec3(0, 2, 0)); pop(c.head + vec3(0, 0.7f, 0), "THE WARDEN DROPPED A KEYCARD", DC_RED); }
        }
        if (!raid_.unlocked[1]) {
            for (Item& it : c.items->items()) {
                if (it.gone || it.kind != I_KEY_RED || glm::length(it.pos - (O_ + R.reader + vec3(0, 1.5f, 0))) > 0.55f) continue;
                it.gone = true; raid_.unlocked[1] = true;
                c.sfx(SND_BEEP, O_ + R.reader, 1.0f); c.sfx(SND_DOOR, doorPos(1), 1.0f, 0.6f);
                pop(O_ + R.reader + vec3(0, 2.2f, 0), "CHECKPOINT 2 OPEN", DC_GREEN);
            }
        }
        // the three power nodes
        if (!raid_.unlocked[0]) {
            int left = 0;
            for (int i = 0; i < 3; ++i) left += raid_.nodeAlive[i] ? 1 : 0;
            if (left == 0) { raid_.unlocked[0] = true; pop(O_ + R.doorA + vec3(0, 6, 3), "CHECKPOINT 1 OPEN", DC_GREEN); c.sfx(SND_DOOR, doorPos(0), 1.0f, 0.6f); }
        }
        if (!raid_.unlocked[2] && raid_.stage >= 3 && livingIn(3) == 0 && raid_.waves[3]) { labClear_ = true; }
        // restock bay and lab console panels live in the Ui; their buttons arrive through click()
    }
    vec3 nodeCentre(int i) const { return O_ + info_.raid.nodes[i] + vec3(0, 2.7f, 0); }
    void nodeHurt(ModeCtx& c, int i, float dmg) {
        if (!raid_.nodeAlive[i]) return;
        raid_.nodeHp[i] -= dmg;
        c.sfxUi(SND_HITMARK, 0.5f);
        if (raid_.nodeHp[i] <= 0) {
            raid_.nodeAlive[i] = false;
            booms_.push_back({nodeCentre(i), 0.0f, 4.0f, DC_NEON_RED});
            c.sfx(SND_CRACK, nodeCentre(i), 1.0f, 0.7f); c.sfx(SND_GLASS, nodeCentre(i), 1.0f);
            int left = 0; for (int k = 0; k < 3; ++k) left += raid_.nodeAlive[k] ? 1 : 0;
            pop(nodeCentre(i) + vec3(0, 1.0f, 0), left ? ("NODE DESTROYED - " + std::to_string(left) + " LEFT") : "ALL NODES DESTROYED", DC_YELLOW);
        }
    }
    float nodeRay(ModeCtx& c, const vec3& o, const vec3& d, float maxLen, float dmg) {
        float best = -1.0f;
        for (int i = 0; i < 3; ++i) {
            if (!raid_.nodeAlive[i]) continue;
            const vec3 oc = nodeCentre(i) - o;
            const float t = glm::dot(oc, d);
            if (t < 0 || t > maxLen || glm::length(oc - d * t) > 0.8f) continue;
            if (best < 0 || t < best) best = t;
            nodeHurt(c, i, dmg);
        }
        return best;
    }
    void nodeBlast(ModeCtx& c, const vec3& at, float radius, float dmg) {
        for (int i = 0; i < 3; ++i) if (raid_.nodeAlive[i] && glm::length(nodeCentre(i) - at) < radius + 0.7f) nodeHurt(c, i, dmg);
    }

    // ---- the Overmind ----
    void overmind(ModeCtx& c) {
        Boss& B = boss_;
        const float dt = c.dt;
        const RaidInfo& R = info_.raid;
        B.pos = O_ + R.coreCentre + vec3(0, 1.2f * std::sin(B.t * 0.7f), 0);
        const bool rage = B.hp < B.maxHp * 0.66f, fury = B.hp < B.maxHp * 0.33f;
        B.phase = fury ? 2 : rage ? 1 : 0;
        int adds = 0;
        for (const Enemy& e : enemies_) if (e.alive && e.poi == -7) ++adds;
        // fans of orbs at the player
        raid_.orbT -= dt;
        if (raid_.orbT <= 0) {
            raid_.orbT = fury ? 1.7f : rage ? 2.3f : 3.0f;
            const vec3 from = B.pos + vec3(0, 0.2f, 5.0f);
            const int n = fury ? 7 : 5;
            for (int i = 0; i < n; ++i) {
                const vec3 aim = c.head + vec3(0, -0.2f, 0) + vec3((i - n / 2) * 1.6f, rng_.range(-0.4f, 0.4f), 0);
                Plasma pl; pl.p = from; pl.v = glm::normalize(aim - from) * (fury ? 16.0f : 13.0f); pl.life = 4.5f; pl.dmg = 17.0f; pl.tdmg = 0.0f; pl.r = 1.0f; pl.kind = 0;
                plasma_.push_back(pl);
            }
            c.sfx(SND_STUN, from, 1.0f, 0.45f);
        }
        // minions
        raid_.addsT -= dt;
        if (raid_.addsT <= 0 && adds < 6) {
            raid_.addsT = fury ? 9.0f : 13.0f;
            for (int i = 0; i < 3; ++i) { addEnemy(E_LEAPER, B.pos + vec3(rng_.range(-8.0f, 8.0f), 0, rng_.range(5.0f, 10.0f)) - vec3(0, B.pos.y, 0) + vec3(0, O_.y, 0), -7); enemies_.back().aggro = true; }
            c.sfx(SND_SHRIEK, B.pos, 1.0f, 0.6f);
        }
        // sweeping beams (second phase): head-height lines through the middle
        if (rage) {
            raid_.beamA += dt * (fury ? 0.85f : 0.55f);
            raid_.beamHurt -= dt;
            const vec3 cc = O_ + R.coreCentre;
            for (int k = 0; k < (fury ? 3 : 2); ++k) {
                const float a = raid_.beamA + k * (fury ? 2.094f : 3.14159f);
                const vec3 dir(std::sin(a), 0, std::cos(a));
                const vec3 rel = vec3(c.head.x - cc.x, 0, c.head.z - cc.z);
                const float along = glm::dot(rel, dir), across = std::fabs(rel.x * dir.z - rel.z * dir.x);
                if (along > 1.0f && along < 30.0f && across < 0.55f && c.head.y - O_.y > 0.75f && c.head.y - O_.y < 2.0f && raid_.beamHurt <= 0) { raid_.beamHurt = 0.45f; hurtPlayer(c, 16.0f, cc); }
            }
            if (std::fmod(B.t, 0.6f) < dt) c.sfx(SND_HUM, cc, 0.5f, 0.6f);
        }
        if (B.hp < B.maxHp * 0.66f && B.aux == 0) { B.aux = 1; banner_ = 3.0f; bannerLine_ = "THE OVERMIND"; bannerSub_ = "THE BEAMS SWEEP AT HEAD HEIGHT - DUCK OR GET BEHIND A PILLAR"; c.sfx(SND_ROAR, B.pos, 1.0f, 0.4f); }
        if (B.hp < B.maxHp * 0.33f && B.aux == 1) { B.aux = 2; banner_ = 3.0f; bannerLine_ = "THE OVERMIND"; bannerSub_ = "FURY"; c.sfx(SND_ROAR, B.pos, 1.0f, 0.35f); }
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
            if (!it || (it->kind != I_PISTOL && it->kind != I_SHOTGUN && it->kind != I_RIFLE)) continue;
            const int mag = it->kind == I_PISTOL ? 12 : it->kind == I_RIFLE ? 24 : 6;
            if (it->ammo <= 0 && reload_[h] <= 0 && ammo_ > 0) { const int n = std::min(mag, ammo_); it->ammo = n; ammo_ -= n; reload_[h] = 0.9f; c.sfx(SND_CLICK, it->pos, 0.8f); }
            const bool auto_ = it->kind == I_RIFLE && c.hands[h].shooting();
            if (!(trigEdge_[h] || auto_) || cd_[h] > 0 || reload_[h] > 0) continue;
            if (it->ammo <= 0) { c.sfx(SND_EMPTY, it->pos, 0.8f); continue; }
            --it->ammo;
            const bool shot = it->kind == I_SHOTGUN;
            cd_[h] = shot ? 0.85f : it->kind == I_RIFLE ? 0.1f : 0.2f;
            const vec3 o = c.hands[h].pos + c.hands[h].forward() * 0.25f, fw = glm::normalize(c.hands[h].forward());
            c.sfx(shot ? SND_SHOTGUN : SND_SHOT, o, 1.0f);
            c.haptic(h, shot ? 1.0f : 0.7f);
            for (Enemy& e : enemies_) if (e.alive && glm::length(e.pos - c.head) < 45.0f) e.aggro = true;
            const int pellets = shot ? 7 : 1;
            for (int p = 0; p < pellets; ++p) fire(c, o, shot ? glm::normalize(fw + rng_.unit() * 0.07f) : (it->kind == I_RIFLE ? glm::normalize(fw + rng_.unit() * 0.008f) : fw), shot ? 15.0f : it->kind == I_RIFLE ? 21.0f : 26.0f, shot ? 24.0f : it->kind == I_RIFLE ? 110.0f : 70.0f);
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
            const float sc = e.elite ? 2.0f : (e.kind == E_BRUTE ? 1.5f : 1.0f);
            auto ray = [&](const vec3& ctr, float rad) { const vec3 oc = ctr - o; const float t = glm::dot(oc, d); if (t < 0 || t > best) return -1.0f; return glm::length(oc - d * t) < rad ? t : -1.0f; };
            const float th = ray(e.pos + vec3(0, 1.55f * sc, 0), 0.22f * sc), tc = ray(e.pos + vec3(0, 0.9f * sc, 0), 0.42f * sc);
            if (th >= 0 && th < best) { best = th; hit = &e; head = true; }
            else if (tc >= 0 && tc < best) { best = tc; hit = &e; head = false; }
        }
        { const float bt = bossRay(c, o, d, best, dmg * 1.4f); if (bt > 0 && bt < best) { best = bt; hit = nullptr; } }
        tracers_.push_back({o, o + d * best, 0.05f});
        if (hit) { hurtEnemy(c, *hit, head ? dmg * 2.5f : dmg, d); c.sfxUi(SND_HITMARK, 0.6f); }
        else if (c.world && best < range && !boss_.active) c.gore->splat(wh.point, wh.normal, 0.15f, false);
    }
    void melee(ModeCtx& c) {
        for (int h = 0; h < 2; ++h) {
            const float sp = glm::length(c.hands[h].vel);
            if (sp < 4.0f || c.items->held(h)) continue;
            for (int i = 0; i < 3; ++i) if (raid_.nodeAlive[i] && glm::length(c.hands[h].pos - nodeCentre(i)) < 0.9f && nodeCool_[h] <= 0) { nodeCool_[h] = 0.25f; nodeHurt(c, i, 10.0f + sp * 2.0f); c.haptic(h, 0.7f); c.sfx(SND_CLANG, c.hands[h].pos, 0.8f); }
            nodeCool_[h] = std::max(0.0f, nodeCool_[h] - c.dt * 0.5f);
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
        const vec3 up = p + vec3(0, 0.25f, 0);
        if (tier >= 2 && r < 0.5f) { const int v = val(60, 110); loot_ += v; pop(p, "ALIEN TECH $" + std::to_string(v), DC_SLIME); }
        else if (r < 0.2f) { const int v = val(8, 16); loot_ += v; pop(p, "SCRAP $" + std::to_string(v), DC_WHITE); }
        else if (r < 0.32f) { const int n = 12 + 6 * tier; ammo_ += n; pop(p, "+" + std::to_string(n) + " AMMO", DC_YELLOW); }
        else if (r < 0.48f) { c.items->spawn(I_FUELCAN, up, vec3(0, 2.0f, 0)); pop(p, "FUEL CAN", DC_ORANGE); }
        else if (r < 0.60f) { c.items->spawn(I_REPAIR, up, vec3(0, 2.0f, 0)); pop(p, "REPAIR KIT", DC_GREEN); }
        else if (r < 0.70f) { ++meds_; pop(p, "MEDKIT", DC_GREEN); }
        else if (r < 0.82f) {   // weapon parts: heavy ammo
            const int k = rng_.i(3);
            if (k == 0) { cells_ += 20 + 8 * tier; pop(p, "ENERGY CELLS", DC_CYAN); }
            else if (k == 1) { shells_ += 8 + 3 * tier; pop(p, "FLAK SHELLS", DC_YELLOW); }
            else { rockets_ += 2 + tier; pop(p, "ROCKETS", DC_ORANGE); }
        }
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
            place(p, info_.store, 1.25f, 1.1f);
            p.title = "GENERAL STORE"; p.accent = DC_SKY;
            p.clearContent();
            std::snprintf(buf, sizeof buf, "CASH $%d", cash_); p.text(buf, 0, 0.78f, 0.011f, DC_GREEN);
            auto row = [&](int id, const char* label, int cost, float y) { char t[64]; std::snprintf(t, sizeof t, "%s  $%d", label, cost); p.add(id, t, 0, y, 1.05f, 0.09f, cash_ >= cost ? DC_WHITE : DC_STONE, cash_ >= cost); };
            row(B_MED, "MEDKIT", 50, 0.54f);
            row(B_AMMO, "9MM AMMO +24", 30, 0.32f);
            row(B_CELLS, "ENERGY CELLS +40", 60, 0.10f);
            row(B_SHELLS, "FLAK SHELLS +10", 40, -0.12f);
            row(B_ROCKETS, "ROCKETS +4", 80, -0.34f);
            std::snprintf(buf, sizeof buf, "9MM %d  CELLS %d  SHELLS %d  ROCKETS %d", ammo_, cells_, shells_, rockets_); p.text(buf, 0, -0.62f, 0.0075f, DC_STONE);
            p.text("HEAVY WEAPONS ARE ON THE TRUCK - GRAB A HANDLE", 0, -0.8f, 0.0072f, DC_STONE);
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
        if (c.head.z - O_.z < info_.raid.yardZ0 + 40.0f) {   // restock bay and lab console (only built near the end of the road)
            UiPanel& p = ui_.panel(P_RESTOCK);
            place(p, info_.raid.restock, 1.2f, 0.85f, 1.7f);
            p.title = "RESTOCK BAY"; p.accent = DC_SKY;
            p.clearContent();
            std::snprintf(buf, sizeof buf, "CASH $%d   HP %d", cash_, (int)std::lround(std::max(0.0f, hp_))); p.text(buf, 0, 0.6f, 0.010f, DC_GREEN);
            auto row = [&](int id, const char* label, int cost, float y, bool ok) { char t[64]; std::snprintf(t, sizeof t, "%s  $%d", label, cost); p.add(id, t, 0, y, 1.0f, 0.09f, ok && cash_ >= cost ? DC_WHITE : DC_STONE, ok && cash_ >= cost); };
            row(B_REFILL, "REFILL ALL AMMO", 80, 0.34f, true);
            row(B_HEAL, "FULL HEAL", 60, 0.12f, hp_ < kHpMax - 1.0f);
            row(B_KITBUY, "HULL REPAIR KIT", 100, -0.1f, true);
            p.text("THE KEYCARD READER IS BESIDE DOOR B", 0, -0.45f, 0.0072f, DC_STONE);
            UiPanel& q = ui_.panel(P_CONSOLE);
            q.center = O_ + info_.raid.console.pos + vec3(0, 1.9f, 1.0f);
            q.right = vec3(1, 0, 0); q.up = vec3(0, 1, 0); q.hw = 0.9f; q.hh = 0.5f;
            q.title = "CORE ACCESS"; q.accent = DC_ORANGE;
            q.clearContent();
            const int alive = livingIn(3);
            if (raid_.unlocked[2]) q.text("CORE DOOR OPEN", 0, 0.1f, 0.012f, DC_GREEN);
            else if (!raid_.waves[3]) q.text("LAB LOCKED DOWN", 0, 0.1f, 0.011f, DC_RED);
            else if (alive > 0) { std::snprintf(buf, sizeof buf, "HOSTILES IN THE LAB: %d", alive); q.text(buf, 0, 0.1f, 0.010f, DC_RED); }
            else q.add(B_OVERRIDE, "OPEN THE CORE", 0, 0.0f, 0.7f, 0.1f, DC_GREEN, true);
        } else { ui_.remove(P_RESTOCK); ui_.remove(P_CONSOLE); }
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
        case B_REFILL: if (spend(80)) { ammo_ = std::max(ammo_, 72); cells_ = std::max(cells_, 80); shells_ = std::max(shells_, 30); rockets_ = std::max(rockets_, 10); pop(c.head + vec3(0, 0.6f, 0), "AMMO RESTOCKED", DC_YELLOW); } break;
        case B_HEAL: if (hp_ < kHpMax - 1.0f && spend(60)) { hp_ = kHpMax; pop(c.head + vec3(0, 0.6f, 0), "HEALED", DC_GREEN); } break;
        case B_KITBUY: if (spend(100)) c.items->spawn(I_REPAIR, c.head + vec3(0, 0.1f, 0) + glm::normalize(flat(c.fwd) + vec3(0, 0.001f, 0)) * 0.6f); break;
        case B_OVERRIDE: if (!raid_.unlocked[2]) { raid_.unlocked[2] = true; c.sfxUi(SND_CONFIRM, 0.8f); c.sfx(SND_DOOR, doorPos(2), 1.0f, 0.6f); pop(doorPos(2) + vec3(0, 7, 2), "THE CORE IS OPEN", DC_ORANGE); } break;
        case B_CELLS: if (spend(60)) cells_ += 40; break;
        case B_SHELLS: if (spend(40)) shells_ += 10; break;
        case B_ROCKETS: if (spend(80)) rockets_ += 4; break;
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
        if (e.kind == E_LEAPER) {
            float lie = 0;
            vec3 pos = e.pos;
            if (!e.alive) { lie = -std::min(1.0f, e.deadT * 3.0f) * 1.4f; pos.y -= std::max(0.0f, e.deadT - 6.0f) * 0.4f; }
            else if (e.leapT > 0) lie = 0.6f - 1.2f * (1.0f - e.leapT / 0.85f);
            roadfx::drawHound(b, pos, e.yaw, e.phase * 1.4f, 0.5f + 0.5f * std::sin(time * 6.0f + e.seed * 9.0f), e.flash > 0, lie);
            return;
        }
        const bool alien = e.kind >= E_ALIEN;   // aliens and brutes
        const float sc = e.elite ? 2.0f : (e.kind == E_BRUTE ? 1.5f : 1.0f);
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
        if (e.elite && e.alive) b.box(pos + vec3(0, 3.0f, 0), {0.2f, 0.2f, 0.2f}, 0, DC_NEON_RED, true);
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
    std::vector<Shot> shots_;
    std::vector<Boom> booms_;
    std::vector<Mount> mounts_;
    Boss boss_;
    Raid raid_;
    float nodeCool_[2] = {0, 0};
    bool labClear_ = false;
    bool doorsDirty_ = true;
    int forceBoss_ = -1, bossNext_ = 0, bossKills_ = 0, cells_ = 60, shells_ = 24, rockets_ = 6;
    float bossSide_ = 1.0f, lungeT_ = 0, arcCells_ = 0, pourT_[2] = {0, 0}, mercyT_ = 0, stepDist_ = 0;
    vec3 lastHeadL_{0};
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

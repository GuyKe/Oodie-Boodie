#pragma once
#include <memory>
#include <string>
#include <vector>

#include "ape/geo.h"
#include "ape/gore.h"
#include "ape/items.h"
#include "ape/progress.h"
#include "ape/types.h"
#include "audio/audio.h"
#include "render/renderer.h"

// Zones: each map has its own static mesh, collision and lights; only the zone you are in is drawn and collided with.
enum Zone { Z_HUB, Z_BASE, Z_WAREHOUSE, Z_SPLASH, Z_GAMES, Z_RIVALRY, Z_BACKROOMS, Z_ROAD, Z_COUNT };
inline glm::vec3 zoneOrigin(int z) { return {1000.0f * z, 0.0f, 0.0f}; }

// The doors of the hub, and so the modes.
enum Door { D_BASE, D_MONSTER, D_HUNT, D_SPLASH, D_GAMES, D_RIVALRY, D_BACKROOMS, D_ROAD, D_COUNT };   // D_ROAD has no gate: you reach it through the green zone
const char* doorName(int d);
const char* doorTagline(int d);

// What a mode sees and can do each frame.
struct ModeCtx {
    float dt = 1.0f / 72.0f, time = 0;
    glm::vec3 head{0}, fwd{0, 0, -1};
    HandIn hands[2];
    const CollisionWorld* world = nullptr;
    Gore* gore = nullptr;
    ItemSystem* items = nullptr;
    Progress* prog = nullptr;
    Rng* rng = nullptr;
    std::vector<GameEvent>* ev = nullptr;

    void sfx(int id, const glm::vec3& at, float gain = 1.0f, float pitch = 1.0f) const {
        GameEvent e; e.type = GameEvent::Sfx; e.id = id; e.pos = at; e.gain = gain; e.amount = pitch; e.positional = true; ev->push_back(e);
    }
    void sfxUi(int id, float gain = 1.0f, float pitch = 1.0f) const {
        GameEvent e; e.type = GameEvent::Sfx; e.id = id; e.gain = gain; e.amount = pitch; ev->push_back(e);
    }
    void haptic(int hand, float strength) const { GameEvent e; e.type = GameEvent::Haptic; e.id = hand; e.amount = strength; ev->push_back(e); }
    void music(int id) const { GameEvent e; e.type = GameEvent::Music; e.id = id; ev->push_back(e); }
    void teleport(const glm::vec3& floor) const { GameEvent e; e.type = GameEvent::Teleport; e.pos = floor; e.amount = 1; ev->push_back(e); }
    void carry(const glm::vec3& delta) const { GameEvent e; e.type = GameEvent::Carry; e.pos = delta; ev->push_back(e); }
    void launch(const glm::vec3& v) const { GameEvent e; e.type = GameEvent::Launch; e.pos = v; ev->push_back(e); }
};

struct RunReport {
    bool won = false;
    int xp = 0, scraps = 0, research = 0;
    std::string title;
    std::vector<std::string> lines;
};

class Mode {
public:
    virtual ~Mode() = default;
    virtual const char* name() const = 0;
    virtual int zone() const = 0;
    virtual int door() const = 0;
    virtual void begin(ModeCtx& c) = 0;                // reset and place the player (teleport event)
    virtual void update(ModeCtx& c) = 0;
    virtual void draw(DecorBuilder& b, const glm::vec3& eye, float time) const = 0;   // everything that moves
    virtual std::vector<std::string> hud(const glm::vec3& head) const = 0;          // wrist display lines
    virtual void lighting(const glm::vec3& eye, float time, SceneFrame& s) const;
    virtual bool playerVisible() const { return true; }  // the ape avatar of the player is drawn (false when you are the monster)
    virtual int musicId() const = 0;
    virtual void collisionDirty(bool& flag) { (void)flag; }
    virtual bool takeCollision(std::vector<glm::vec3>&, std::vector<uint32_t>&) { return false; }   // collision that changes during a run (doors)
    virtual void stun(ModeCtx& c, const glm::vec3& origin, const glm::vec3& dir) { (void)c; (void)origin; (void)dir; }   // the stun gun was fired
    virtual float debugGet(const char*) const { return 0.0f; }
    virtual void debugSet(const char* what, float value) { (void)what; (void)value; }   // test hooks
    virtual float moveIntensity() const { return 0.0f; }   // 0..1: how hard the ride shakes the view (drives the comfort vignette)
    virtual void setParty(int players) { (void)players; }   // 1..4: how many in the group (the rest are AI crew)
    virtual bool darkFlashlight() const { return true; }
    virtual std::vector<glm::vec3> debugActors() const { return {}; }   // positions of the living things you can interact with (tests)   // the head torch is on in this mode

    // built once at startup by the game
    MapData& map() { return map_; }
    const MapData& map() const { return map_; }
    virtual void buildMap() = 0;

    // run state shared by every mode
    enum Phase { P_PLAY, P_DYING, P_ENDED };
    Phase phase() const { return phase_; }
    bool finished() const { return phase_ == P_ENDED; }
    bool won() const { return won_; }
    float runTime() const { return t_; }
    RunReport report() const { return report_; }
    float deathCamT() const { return dyingT_; }
    float screenShake() const { return shake_; }
    float hurtFlash() const { return hurt_; }
    float blackout() const;                             // 0..1 how covered the view is (dying, ending)
    std::vector<GameEvent> takeEvents() { std::vector<GameEvent> e; e.swap(ev_); return e; }

protected:
    void startRun(ModeCtx& c);
    void tickBase(ModeCtx& c);                          // advances the clocks and the death/end timers
    void die(ModeCtx& c, const std::string& cause, const glm::vec3& killerAt);
    void finish(ModeCtx& c, bool won);
    virtual void onDeathCam(ModeCtx& c) { (void)c; }
    MapData map_;
    Phase phase_ = P_PLAY;
    bool won_ = false;
    float t_ = 0, dyingT_ = 0, endT_ = 0, shake_ = 0, hurt_ = 0;
    std::string cause_;
    glm::vec3 killer_{0};
    RunReport report_;
    std::vector<GameEvent> ev_;
};

// pick the six brightest lights near the eye (plus a flashlight when asked); `dark` and the sky colour come from the mode
void applyMapLights(const std::vector<MapLight>& lights, const glm::vec3& eye, float time, SceneFrame& s, int firstSlot = 0);
// the wrist display: text on a small panel above the left hand, facing the eye
void drawWristHud(DecorBuilder& b, const glm::vec3& handPos, const glm::quat& handRot, const glm::vec3& eye, const std::vector<std::string>& lines);
// a message floating in front of the face for a moment
void drawBanner(DecorBuilder& b, const glm::vec3& eye, const glm::vec3& fwd, const std::string& line, const std::string& sub, int color, float alpha01);

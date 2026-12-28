#pragma once
#include "game/map.h"
#include "game/rig.h"

// Walks a body along a route on the nav grid.
struct Walker {
    glm::vec3 pos{0}, look{0, 0, 1}, goal{0};
    float yaw = 0;
    std::vector<glm::vec3> path;
    size_t wp = 0;
    bool route(const Map& m, const glm::vec3& to);          // false: no way there
    bool step(float dt, float speed, float turn);           // true once it has arrived
    bool done() const { return wp >= path.size(); }
};

void sfx(std::vector<GameEvent>& ev, int id, const glm::vec3& pos, float gain = 1, float pitch = 1);

// The Husk: it has no eyes. It wanders the danger zone, turns to every sound it hears, and runs at the loud ones.
class Husk {
public:
    enum State { WANDER, LISTEN, GO, HUNT, SEARCH, SCARE };
    static constexpr float kScale = 1.45f;
    void reset(const Map& m, Rng& r, const glm::vec3& awayFrom);
    bool hear(const Map& m, const glm::vec3& p, float loud);         // true when it was close enough to be heard
    // prey: the player's head when it can be caught. Returns true on the frame it grabs somebody.
    bool update(float dt, const Map& m, Rng& r, const glm::vec3* prey, std::vector<GameEvent>& ev);
    void startScare(const Map& m, const glm::vec3& head, const glm::vec3& look, std::vector<GameEvent>& ev);
    void updateScare(float dt, const Map& m, Rng& r, const glm::vec3& look, bool comfort, std::vector<GameEvent>& ev);

    State state = WANDER;
    float fury = 1, keen = 1;    // later nights: faster, better ears
    Walker walk;
    float y = 0;                 // how high it has climbed
    float anger = 0, t = 0;      // 0..1: how sure it is
    RigPose pose;
    // the kill
    float scareT = 0;
    glm::vec3 hold{0};           // where the player's head is kept
    bool holding = false, impact = false, scareDone = false;
    float black = 0, red = 0;
    glm::vec3 wallPoint{0}, wallNormal{0, 0, 1};
    static constexpr float kGrab = 0.28f, kLift = 1.25f, kStare = 3.55f, kWind = 3.95f, kThrow = 4.30f, kEnd = 6.6f;

private:
    void poseWalk(float dt, const Map& m, std::vector<GameEvent>& ev);
    Gait gait_;
    float timer_ = 0, breath_ = 1, repath_ = 0, twitch_ = 0, roll_ = 0, wantRoll_ = 0, since_ = 99;
    glm::vec3 heard_{0}, holdFrom_{0}, face_{0, 0, 1}, throwTo_{0}, faceAt_{0};
    int cue_ = 0;
};

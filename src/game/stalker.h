#pragma once
#include "game/husk.h"

// The Plush, let out of its crate. It hears nothing. It only moves while nobody is looking at it.
class Stalker {
public:
    static constexpr float kScale = 1.45f, kReach = 1.15f, kGrace = 0.55f, kStareDown = 4.0f;
    static constexpr float kDark = 0.45f, kBite = 1.75f, kEnd = 3.4f;       // the kill: black, the face, the bite, the end
    struct View { glm::vec3 head{0}, look{0, 0, 1}; bool lamp = true, on = false, comfort = false; float power = 1; };
    void reset();
    // Returns true on the frame it gets the player. v.on: the player is out in the danger zone and nobody else has them.
    bool update(float dt, const Map& m, Rng& r, const View& v, std::vector<GameEvent>& ev);
    bool place(const Map& m, const glm::vec3& at, const glm::vec3& head);   // stands there now (tests, pictures)
    void leave(float wait) { here = false; wait_ = wait; stare = 0; }
    void startScare(const Map& m, const glm::vec3& head, const glm::vec3& look, std::vector<GameEvent>& ev);
    void updateScare(float dt, std::vector<GameEvent>& ev);

    bool here = false, seen = false, scare = false, impact = false, scareDone = false;
    float fury = 1;                    // speed
    float stare = 0;                   // how long it has been looked at
    float blink = 0;                   // > 0: every light is out for a moment
    float scareT = 0, black = 0, red = 0;
    glm::vec3 hold{0}, face{0, 0, 1};  // the player's head while it has them; where it looks
    Walker walk;
    RigPose pose;
private:
    void stand(float dt, const glm::vec3& head, bool moving);
    Gait gait_;
    float wait_ = 25, repath_ = 0, unseen_ = 0, nextBlink_ = 1.5f, whisper_ = 0, drag_ = 0, lost_ = 0;
};

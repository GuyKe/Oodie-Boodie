#pragma once
#include "game/husk.h"

// Things that are only there to frighten: the lights failing one after the other, somebody standing at the end of the hall or
// right behind you, words on the wall, and sounds that nobody made. The more afraid you are, the more of it there is.
class Fright {
public:
    enum Kind { WATCH, BEHIND, RUN };
    void reset(uint32_t seed);
    // on: the player is out in the danger zone and nothing has hold of them
    void update(float dt, const Map& m, const glm::vec3& head, const glm::vec3& forward, bool on, std::vector<GameEvent>& ev);
    float light() const;                        // what is left of the lamps (1 = all of it)
    glm::vec4 closing() const;                  // the lamps further than w from xyz have died (w = 0: none)
    bool watching() const { return watch_ && kind_ == WATCH; }
    bool figure() const { return watch_; }      // somebody is there (any kind)
    Kind kind() const { return kind_; }
    const glm::vec3& watcherPos() const { return at_; }
    const RigPose& watcher() const { return pose_; }
    bool blackout() const { return dark_ > 0; }
    void startBlackout(std::vector<GameEvent>& ev);
    void startClosing(const glm::vec3& head, std::vector<GameEvent>& ev);
    bool summon(const Map& m, const glm::vec3& head, const glm::vec3& forward);   // false: nowhere to stand in sight
    bool sneak(const Map& m, const glm::vec3& head, const glm::vec3& forward);    // right behind the player
    bool dash(const Map& m, const glm::vec3& head, const glm::vec3& forward);     // across the way, very fast
    bool write(const Map& m, const glm::vec3& head, const glm::vec3& forward, bool ahead = false);    // on a wall nobody is looking at
    bool writing() const { return ink_ > 0; }
    const glm::vec3& writingAt() const { return inkAt_; }
    void draw(Builder& b, const glm::vec3& eye) const;
    float takeJolt() { const float j = jolt_; jolt_ = 0; return j; }              // how badly that startled the player
    // set by the game
    float pace = 1, fear = 0;                   // later nights and frightened people see more
    std::string name = "APE";
private:
    void vanish(std::vector<GameEvent>& ev);
    void poseStand(const glm::vec3& head, float reach);
    Rng r_{9};
    float dark_ = 0, darkFor_ = 0, nextDark_ = 40, nextWatch_ = 25, nextSound_ = 14, blink_ = 0, nextInk_ = 35;
    float age_ = 0, stared_ = 0, step_ = 0, jolt_ = 0;
    float close_ = -1, ink_ = 0, inkSize_ = 0.2f;
    int steps_ = 0, rings_ = 0;
    bool watch_ = false, growled_ = false;
    Kind kind_ = WATCH;
    glm::vec3 at_{0}, stepAt_{0}, stepDir_{0}, closeAt_{0}, inkAt_{0}, inkN_{0, 0, 1};
    std::string ink1_;
    Walker walk_;
    Gait gait_;
    RigPose pose_;
};

constexpr int kNoteCount = 10, kNoteLines = 4;
extern const char* const kNotes[kNoteCount][kNoteLines];

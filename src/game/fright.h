#pragma once
#include "game/husk.h"

// Things that are only there to frighten: the lights failing, somebody standing at the end of the hall, and sounds behind your back.
class Fright {
public:
    void reset(uint32_t seed);
    // on: the player is out in the danger zone and nothing has hold of them
    void update(float dt, const Map& m, const glm::vec3& head, const glm::vec3& forward, bool on, std::vector<GameEvent>& ev);
    float light() const;                        // what is left of the lamps (1 = all of it)
    bool watching() const { return watch_; }
    const glm::vec3& watcherPos() const { return at_; }
    const RigPose& watcher() const { return pose_; }
    bool blackout() const { return dark_ > 0; }
    void startBlackout(std::vector<GameEvent>& ev);
    bool summon(const Map& m, const glm::vec3& head, const glm::vec3& forward);   // false: nowhere to stand in sight
private:
    void vanish(std::vector<GameEvent>& ev);
    Rng r_{9};
    float dark_ = 0, darkFor_ = 0, nextDark_ = 40, nextWatch_ = 25, nextSound_ = 14, blink_ = 0;
    float age_ = 0, stared_ = 0, step_ = 0;
    int steps_ = 0;
    bool watch_ = false, growled_ = false;
    glm::vec3 at_{0}, stepAt_{0}, stepDir_{0};
    RigPose pose_;
};

constexpr int kNoteCount = 10, kNoteLines = 4;
extern const char* const kNotes[kNoteCount][kNoteLines];

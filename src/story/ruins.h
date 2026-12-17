#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"
#include "story/story.h"

// The brick rooms after the Snappy tutorial. Room 1: three coloured switches and a riddle on the wall. Room 2: four gems
// that flash a pattern to repeat. Room 3: a save point. Gates in the two doorways open when a puzzle is solved.
// Touch things with your hands. Pure logic plus geometry, so it can be tested headless.
class Ruins {
public:
    void init(const MapLayout& scaledLayout);
    // Hands in world space (the pinned hand positions).
    void update(float dt, const HandIn hands[2]);
    std::vector<StoryEvent> takeEvents() {
        std::vector<StoryEvent> e;
        e.swap(events_);
        return e;
    }
    // Static scenery (pillars, signs, torches, sockets) and its collision.
    void buildStatic(DecorMesh& out);
    // Things that change: switches, gems, gates, the save star, the save message. `eye` for billboards.
    void buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const;
    // Collision of pillars + closed gates; true when it changed since the last call (also the first time).
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);

    // State, for the app and the tests
    bool switchesSolved() const { return switchesSolved_; }
    bool gemsSolved() const { return gemsSolved_; }
    bool saved() const { return saved_; }
    bool takeSaveTouch() { bool t = saveTouched_; saveTouched_ = false; return t; }
    void showSaved() { messageClock_ = 7.0f; }
    // restore progress from a save file: solved puzzles leave their gates open
    void restore(bool switches, bool gems);
    float gateOpen(int i) const { return gate_[i]; }     // 0 closed .. 1 open
    glm::vec3 switchPos(int i) const;
    glm::vec3 gemPos(int i) const;
    glm::vec3 startPos() const;
    glm::vec3 starPos() const;
    const std::vector<int>& sequence() const { return seq_; }
    bool showing() const { return mode_ == SHOW; }
    bool waitingForInput() const { return mode_ == INPUT; }
    int litGem() const { return lit_; }
    static constexpr int kSwitchSolution[3] = {2, 0, 1};  // right (fire), left (sky), middle (grass)

private:
    enum GemMode { IDLE, SHOW, INPUT, DONE } mode_ = IDLE;
    glm::vec3 pos(int room, float x, float y, float z) const;
    void touchSwitch(int i, int hand);
    void touchGem(int i, int hand);
    void emit(StoryEvent::Type t, int id = 0, float amount = 0);
    void failSound();
    void newSequence();

    MapLayout L_;
    std::vector<StoryEvent> events_;
    float clock_ = 0;
    // switches
    std::vector<int> pressed_;
    bool switchLit_[3] = {false, false, false};
    float switchFlash_[3] = {0, 0, 0};
    bool switchesSolved_ = false;
    // gems
    std::vector<int> seq_;
    int shownSteps_ = 0, inputSteps_ = 0, lit_ = -1;
    float showClock_ = 0, litClock_ = 0, gemFlash_[4] = {0, 0, 0, 0};
    bool gemsSolved_ = false;
    uint32_t rng_ = 987654321;
    // gates, save point
    float gate_[2] = {0, 0};
    bool gateOpening_[2] = {false, false};
    bool saved_ = false, saveTouched_ = false;
    float messageClock_ = 0;
    // touch tracking
    bool near_[2][10] = {};
    float cooldown_ = 0;
    bool collisionDirty_ = true;
    std::vector<glm::vec3> pillarPos_;
    std::vector<uint32_t> pillarIdx_;
};

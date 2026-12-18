#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"
#include "story/story.h"

// The rooms after the save point: the Warden's Hall, Glowmere, the Lanternmother's Lair, the Overlook, the Whisper Garden and the Throne of Echoes, the scenery of every
// ruin room, the encounter spots (a monster waits in each area), the doors that stay shut until their room's trial is done,
// the glow-cap puzzle and the save stars. Pure logic plus geometry (testable headless).
class Deep {
public:
    static constexpr int kEncounters = 9;
    static constexpr int kGates = 4;
    static constexpr int kStars = 4;  // 0: the ruins' save point (room 2), 1: Glowmere, 2: the Overlook, 3: the Throne of Echoes
    struct Encounter {
        int enemy;
        int room;
        float fromX;   // offset from the room's west wall where the monster steps out
    };
    static const Encounter& encounter(int i);

    void init(const MapLayout& scaledLayout);
    // head and hands in world space
    void update(float dt, const HandIn hands[2], const glm::vec3& head);
    std::vector<StoryEvent> takeEvents() {
        std::vector<StoryEvent> e;
        e.swap(events_);
        return e;
    }
    void buildStatic(DecorMesh& out);
    void buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const;
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);

    // Encounters
    int pendingEncounter(const glm::vec3& head) const;  // the first undone encounter the head is standing in, or -1
    void markDone(int enc) { done_ |= 1u << enc; refreshGates(); }
    bool isDone(int enc) const { return (done_ >> enc) & 1u; }
    // Progress (for save files)
    uint32_t doneMask() const { return done_; }
    bool chimeSolved() const { return chime_; }
    void restore(uint32_t doneMask, bool chime);
    // Save stars
    int takeStarTouch() { int s = starTouched_; starTouched_ = -1; return s; }
    glm::vec3 starPos(int i) const;
    glm::vec3 respawnPos(int i) const;  // where you stand after loading or dying
    void showSaved(int star) { messageStar_ = star; messageClock_ = 6.0f; }
    bool ending() const { return ending_; }
    float endingTime() const { return endingClock_; }
    // Gates and puzzle
    float gateOpen(int i) const { return gate_[i]; }  // 0 closed .. 1 open (i: east of rooms 3, 4, 5, 7)
    glm::vec3 capPos(int i) const;
    int capsPressed() const { return (int)pressed_.size(); }
    static constexpr int kCapSolution[5] = {1, 3, 0, 4, 2};  // press the caps in this left-to-right order of their positions
    int roomOf(const glm::vec3& p) const;                     // which ruin room a point is in, or -1

private:
    void emit(StoryEvent::Type t, int id = 0, float amount = 0);
    void refreshGates();
    void touchCap(int i, int hand);
    glm::vec3 pos(int room, float x, float y, float z) const;

    MapLayout L_;
    std::vector<StoryEvent> events_;
    float clock_ = 0, cooldown_ = 0, messageClock_ = 0, endingClock_ = 0;
    uint32_t done_ = 0;
    bool chime_ = false, ending_ = false;
    float gate_[kGates] = {};
    bool gateOpening_[kGates] = {};
    std::vector<int> pressed_;
    bool capLit_[5] = {false, false, false, false, false};
    float capFlash_[5] = {0, 0, 0, 0, 0};
    bool near_[2][12] = {};
    int starTouched_ = -1, messageStar_ = 0;
    bool collisionDirty_ = true;
    std::vector<glm::vec3> solidPos_;
    std::vector<uint32_t> solidIdx_;
};

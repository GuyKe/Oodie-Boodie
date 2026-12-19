#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "decor/decor.h"
#include "render/renderer.h"
#include "story/story.h"

// The lobby: a hub that looks like it was made by one person in two weeks. A big grey room with five doors to the horror
// modes (plus a door to the old game), a mirror with free hats, an NPC stuck in a T-pose and a few bugs left in on purpose:
// a missing texture, flickering overlapping floor decals, a crate that sinks through the floor, typos on the signs, a hole in
// the floor (fall in and you are put back at the start) and a button that says DO NOT PRESS.
// Pure logic plus geometry, so it is testable headless; the Game decides what the doors do.
class Lobby {
public:
    enum Door { D_BACKROOMS, D_WOODS, D_NIGHT, D_BASEMENT, D_CHASE, D_OLD, D_COUNT };

    static bool inside(const glm::vec3& p) { return p.x > 255.0f && p.x < 380.0f; }
    static glm::vec3 center() { return {300.0f, 0.0f, 0.0f}; }
    static constexpr float kHalfX = 18.0f, kHalfZ = 14.0f, kHeight = 6.0f;

    void init();
    void update(float dt, const HandIn hands[2], const glm::vec3& head);
    std::vector<StoryEvent> takeEvents() { std::vector<StoryEvent> e; e.swap(events_); return e; }
    int takeDoor() { int d = door_; door_ = -1; return d; }              // a door you just walked into, or -1
    int takeCosmetic() { int c = cosmeticPicked_; cosmeticPicked_ = -1; return c; }
    void setCosmetic(int c) { cosmetic_ = c; }
    void setBeaten(uint32_t mask) { beaten_ = mask; }                     // bit per door: you have won that mode
    void showBanner(const std::vector<std::string>& lines) { banner_ = lines; bannerClock_ = 14.0f; }
    void setLocked(float seconds) { lock_ = seconds; }                    // doors ignore you for a moment (after you arrive)
    bool fellOut(const glm::vec3& head) const { return inside(head) && head.y < -7.0f; }
    bool glitching() const { return glitch_ > 0; }

    void buildStatic(DecorMesh& out);
    void buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const;
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);

    glm::vec3 spawn() const { return {300.0f, 0.0f, 10.0f}; }
    glm::vec3 doorPos(int d) const;                  // on the floor in front of the door
    glm::vec3 returnPoint(int d) const;              // where you stand after a mode ends
    glm::vec3 pedestalPos(int cosmetic) const;       // where a hand touches to wear it
    glm::vec3 buttonPos() const { return {292.5f, 1.15f, 4.5f}; }
    glm::vec3 holeCenter() const { return {310.5f, 0.0f, 9.5f}; }
    MirrorSetup mirror() const;
    float doorCharge(int d) const { return charge_[d]; }
    static const char* doorLabel(int d);

private:
    void emit(StoryEvent::Type t, int id = 0, float amount = 0, float gain = 0);
    std::vector<StoryEvent> events_;
    float clock_ = 0, lock_ = 0, bannerClock_ = 0, glitch_ = 0, buttonCool_ = 0;
    float charge_[D_COUNT] = {};
    int door_ = -1, cosmeticPicked_ = -1, cosmetic_ = 0;
    bool near_[2][8] = {}, nearButton_[2] = {};
    uint32_t beaten_ = 0;
    std::vector<std::string> banner_;
    std::vector<glm::vec3> solidPos_;
    std::vector<uint32_t> solidIdx_;
    bool collisionDirty_ = true;
};

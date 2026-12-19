#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"
#include "render/renderer.h"
#include "story/story.h"

// The lobby: "the Core", a hub of steel and glowing lines (the title menu floats above its centre), with a wardrobe to the west
// (mirror and cosmetic pedestals), the mode hall to the east (four glowing pads: story, Snappy's class, boss rush, rematch hall)
// and the gallery to the north (a jukebox with every music track and statues of the monsters you have met).
// Pure logic plus geometry, so it is testable headless; the Game decides what the pads do.
class Lobby {
public:
    enum Pad { PAD_STORY, PAD_TRAINING, PAD_RUSH, PAD_REMATCH, PAD_COUNT };
    static constexpr int kTracks = 8;

    void init(const LobbyLayout& layout);
    // head and hands in world space
    void update(float dt, const HandIn hands[2], const glm::vec3& head);
    std::vector<StoryEvent> takeEvents() { std::vector<StoryEvent> e; e.swap(events_); return e; }
    int takePad() { int p = pad_; pad_ = -1; return p; }                 // a pad that just finished charging, or -1
    int takeCosmetic() { int c = cosmeticPicked_; cosmeticPicked_ = -1; return c; }
    void setCosmetic(int c) { cosmetic_ = c; }
    void setStoryLabel(const std::string& l) { storyLabel_ = l; }          // "NEW GAME" / "CONTINUE"
    void showBanner(const std::vector<std::string>& lines) { banner_ = lines; bannerClock_ = 12.0f; }
    void setPadsLocked(float seconds) { lock_ = seconds; }                 // pads ignore you for a moment (after you arrive)

    void buildStatic(DecorMesh& out);
    // seenMask: bit per EnemyId you have met (the gallery statues)
    void buildDynamic(DecorMesh& out, const glm::vec3& eye, float time, uint32_t seenMask) const;
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);

    int roomOf(const glm::vec3& p) const;            // 0 hub, 1 wardrobe, 2 mode hall, 3 gallery, -1 elsewhere (corridors count as the hub)
    bool inside(const glm::vec3& p) const { return p.x > 255.0f; }   // anywhere in the lobby complex
    glm::vec3 spawn() const { return L_.spawn; }
    glm::vec3 padPos(int pad) const;
    glm::vec3 pedestalPos(int cosmetic) const;       // where a hand touches to wear it
    glm::vec3 discPos(int track) const;              // where a hand touches to play it
    glm::vec3 returnPoint(int pad) const { glm::vec3 p = padPos(pad); p.x -= 3.0f; p.y = 0; return p; }   // where you stand after a mode ends
    MirrorSetup mirror() const;
    int track() const { return track_; }
    float padCharge(int pad) const { return charge_[pad]; }
    static const char* trackName(int i);

private:
    void emit(StoryEvent::Type t, int id = 0, float amount = 0, float gain = 0);
    LobbyLayout L_;
    std::vector<StoryEvent> events_;
    float clock_ = 0, lock_ = 0, cooldown_ = 0, bannerClock_ = 0;
    float charge_[PAD_COUNT] = {};
    int pad_ = -1, cosmeticPicked_ = -1, cosmetic_ = 0, track_ = -1;
    bool near_[2][16] = {};
    std::string storyLabel_ = "NEW GAME";
    std::vector<std::string> banner_;
    std::vector<glm::vec3> solidPos_;
    std::vector<uint32_t> solidIdx_;
    bool collisionDirty_ = true;
};

#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"

// Snappy's introduction: he rises out of the court floor when you leave the tunnel, talks, takes you to a stone room,
// shoots green pellets at you to dodge, and brings you back. Pure logic: no rendering, audio or XR in here, so it can
// be tested headless. The app reads the public state each frame and acts on the events.
struct StoryEvent {
    enum Type { Blip, Thump, Music, Teleport, Haptic } type;
    int id = 0;            // Blip: SoundId voice (0 normal, 1 sweet, 2 evil); Music: MusicId
    glm::vec3 pos{0};      // Teleport: floor point the player is moved to
    float amount = 0;      // Haptic: strength
};

struct Pellet {
    glm::vec3 pos, vel;
    float age = 0;
};

class Story {
public:
    enum Phase { WAIT, RISE, INTRO, BLINK_OUT_ARENA, ARENA_TALK, PELLETS, RESULT_TALK, BLINK_OUT_COURT, CLOSING, DONE };
    enum Voice { VOICE_NORMAL, VOICE_SWEET, VOICE_EVIL };

    void init(const MapLayout& scaledLayout);
    void restart();
    // head: world position of the head; headForward: where it looks; press: the confirm button went down this frame.
    void update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool press);
    std::vector<StoryEvent> takeEvents() {
        std::vector<StoryEvent> e;
        e.swap(events_);
        return e;
    }

    Phase phase() const { return phase_; }
    bool inArena() const { return inArena_; }
    bool snappyVisible() const { return snappyVisible_; }
    glm::mat4 snappyMatrix() const;          // model matrix for the flytrap (feet at its origin)
    glm::vec3 snappyPos() const { return snappyPos_; }
    float riseAmount() const { return rise_; }  // 0 = buried, 1 = out
    // The dialogue box
    bool boxVisible() const { return boxVisible_; }
    const std::vector<std::string>& boxLines() const { return lines_; }  // the whole current sentence, word-wrapped
    int shownChars() const { return shown_; }                            // letters revealed so far (over all lines, spaces counted)
    const std::string& sentence() const { return sentence_; }
    glm::vec3 boxCenter() const { return boxPos_; }
    bool blackout() const { return blackout_; }  // the view is covered (during a teleport)
    const std::vector<Pellet>& pellets() const { return pellets_; }
    int pelletsFired() const { return fired_; }
    bool hit() const { return hit_; }
    int sentencesSpoken() const { return spoken_; }
    glm::vec3 returnPoint() const { return returnPoint_; }
    glm::vec3 arenaStart() const { return arenaStart_; }
    static constexpr int kPelletCount = 14;

private:
    void say(const std::string& text, Voice v);
    void queueIntro();
    void emit(StoryEvent::Type t, int id = 0, glm::vec3 pos = glm::vec3(0), float amount = 0);
    void updateDialogue(float dt, bool press);
    void startArenaPellets();
    void updatePellets(float dt, const glm::vec3& head);

    Phase phase_ = WAIT;
    float t_ = 0;  // time in the phase
    MapLayout L_;
    std::vector<StoryEvent> events_;

    // Snappy
    bool snappyVisible_ = false, inArena_ = false;
    glm::vec3 snappyPos_{0};
    float rise_ = 0, yaw_ = 0, talk_ = 0, clock_ = 0;
    // dialogue
    struct Queued {
        std::string text;
        Voice voice;
    };
    std::vector<Queued> queue_;
    size_t next_ = 0;
    bool boxVisible_ = false;
    std::string sentence_;
    std::vector<std::string> lines_;
    Voice voice_ = VOICE_NORMAL;
    float typeClock_ = 0, holdClock_ = 0;
    int shown_ = 0, total_ = 0, spoken_ = 0;
    glm::vec3 boxPos_{0};
    bool boxPlaced_ = false;
    bool dialogueIdle_ = true;  // nothing left to say in the queue
    uint32_t rng_ = 1234567;
    // arena
    std::vector<Pellet> pellets_;
    int fired_ = 0;
    float fireClock_ = 0;
    bool hit_ = false, blackout_ = false;
    glm::vec3 returnPoint_{0}, arenaStart_{0}, arenaSnappy_{0};
    float blinkClock_ = 0;
};

// Geometry for the dialogue box (billboarded to face `eye`), the pellets and the blackout cover, for the dynamic decor mesh.
void buildStoryDecor(const Story& story, const glm::vec3& eye, float time, DecorMesh& out);
// Word-wrap `text` to lines of at most `width` characters.
std::vector<std::string> wrapText(const std::string& text, int width);

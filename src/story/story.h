#pragma once
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>
#include <string>
#include <vector>

#include "app/map_build.h"
#include "decor/decor.h"

// Snappy's introduction and the first battle. Pure logic: no rendering, audio or XR in here, so it can be tested headless.
// The app reads the public state each frame and acts on the events.
//
// Part 1: leaving the first tunnel makes Snappy rise; he talks, takes you to a stone room, shoots pellets to dodge, and
//         brings you back.
// Part 2: through a short tunnel to a second room Snappy asks "Ready?" and sends you into a battle against a dummy:
//         ACT and FIGHT buttons on your wrists, a laser pointer, a timing bar for FIGHT, ACT options (and SPARE once
//         the dummy likes you). Afterwards he says "You're ready!" and sinks back into the ground.
struct StoryEvent {
    enum Type { Blip, Thump, Music, Teleport, Haptic, Hit, Sfx } type;
    int id = 0;            // Blip: SoundId; Music: MusicId; Haptic: hand (0, 1) or -1 for both
    glm::vec3 pos{0};      // Teleport: floor point the player is moved to
    float amount = 0;      // Sfx: pitch (0 = 1); pos.x = gain (0 = 1). Blip: pitch (0 = normal); Haptic: strength; Teleport: 1 = stand at the real height (rooms), 0 = crawl height (caves)
};

struct Pellet {
    glm::vec3 pos, vel;
    float age = 0;
};

struct StoryButton {
    int id;
    std::string label;
    glm::vec3 center, right, up;  // billboarded to the player's eyes
    float halfW, halfH;
    bool enabled, hot;            // hot: a laser points at it
    int color;                    // DecorColor of the border and text
};

struct HandIn {
    glm::vec3 pos{0};
    glm::quat rot{1, 0, 0, 0};
    bool active = false;
    float trigger = 0;
};

class Story {
public:
    enum Phase {
        WAIT, RISE, INTRO, BLINK_OUT_ARENA, ARENA_TALK, PELLETS, RESULT_TALK, BLINK_OUT_COURT, CLOSING,
        WAIT2, RISE2, READY_TALK, BLINK_OUT_BATTLE, B_INTRO, B_MENU, B_SKILL, B_ACT_MENU, B_RESULT, B_WIN_TALK, BLINK_OUT_ROOM2, END_TALK, SINK, DONE
    };
    enum Voice { VOICE_NORMAL, VOICE_SWEET, VOICE_EVIL, VOICE_DUMMY, VOICE_NONE };
    enum Speaker { SP_SNAPPY, SP_DUMMY };
    enum ButtonId { BTN_ACT = 1, BTN_FIGHT = 2, ACT_CHECK = 10, ACT_TALK, ACT_COMPLIMENT, ACT_DANCE, ACT_SPARE, ACT_BACK };

    void init(const MapLayout& scaledLayout);
    void restart();
    // Hands in world space; call before update.
    void setHands(const HandIn hands[2]) { hands_[0] = hands[0]; hands_[1] = hands[1]; }
    // head: world position of the head; headForward: where it looks; skip: the A button went down this frame.
    void update(float dt, const glm::vec3& head, const glm::vec3& headForward, bool skip);
    // What a click on a button does (the lasers call this; tests call it directly).
    void activate(int buttonId);
    std::vector<StoryEvent> takeEvents() {
        std::vector<StoryEvent> e;
        e.swap(events_);
        return e;
    }

    Phase phase() const { return phase_; }
    bool done() const { return phase_ == DONE; }
    bool started() const { return phase_ != WAIT; }
    void skipToDone() { restart(); phase_ = DONE; }  // a loaded save: the tutorial is over
    bool inArena() const { return inArena_; }
    bool snappyVisible() const { return snappyVisible_; }
    glm::mat4 snappyMatrix() const;          // model matrix for the flytrap (feet at its origin)
    glm::vec3 snappyPos() const { return snappyPos_; }
    float riseAmount() const { return rise_; }  // 0 = buried, 1 = out
    // The dialogue box
    bool boxVisible() const { return boxVisible_; }
    const std::vector<std::string>& boxLines() const { return lines_; }  // the whole current sentence, word-wrapped
    int shownChars() const { return shown_; }                            // letters revealed so far (over all lines)
    const std::string& sentence() const { return sentence_; }
    Speaker speaker() const { return speaker_; }
    Voice voice() const { return voice_; }
    glm::vec3 boxAnchor() const;                  // bottom centre of the box: above whoever is speaking
    bool blackout() const { return blackout_; }   // the view is covered (during a teleport)
    const std::vector<Pellet>& pellets() const { return pellets_; }
    int pelletsFired() const { return fired_; }
    bool hit() const { return hit_; }
    int sentencesSpoken() const { return spoken_; }
    glm::vec3 returnPoint() const { return returnPoint_; }
    glm::vec3 returnPoint2() const { return returnPoint2_; }
    glm::vec3 arenaStart() const { return arenaStart_; }
    static constexpr int kPelletCount = 14;

    // Battle
    bool battleOn() const { return dummyVisible_; }
    glm::vec3 dummyPos() const { return dummyPos_; }
    float dummyWobble() const { return wobble_; }
    int dummyHp() const { return hp_; }
    static constexpr int kDummyHp = 20;
    bool spareReady() const { return spareReady_; }
    bool spared() const { return spared_; }
    const std::vector<StoryButton>& buttons() const { return buttons_; }
    bool skillActive() const { return phase_ == B_SKILL; }
    float skillCursor() const { return cursor_; }        // -1 .. 1 across the bar
    glm::vec3 boardCenter() const { return board_; }
    glm::vec3 boardRight() const { return boardRight_; }
    float lastDamage() const { return lastDamage_; }
    // Lasers
    bool laserOn(int h) const { return h >= 0 && h < 2 && hands_[h].active && laserWanted_; }
    glm::vec3 laserEnd(int h) const { return laserEnd_[h]; }
    const HandIn& hand(int h) const { return hands_[h]; }
    glm::vec3 head() const { return head_; }

private:
    void say(const std::string& text, Voice v, Speaker who = SP_SNAPPY);
    void queueIntro();
    void emit(StoryEvent::Type t, int id = 0, glm::vec3 pos = glm::vec3(0), float amount = 0);
    void updateDialogue(float dt, bool skip);
    void startArenaPellets();
    void updatePellets(float dt, const glm::vec3& head);
    void layoutButtons();
    void updatePointers();
    void finishSkill();
    void actOn(int id);
    void placeBoard();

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
        Speaker who;
    };
    std::vector<Queued> queue_;
    size_t next_ = 0;
    bool boxVisible_ = false;
    std::string sentence_;
    std::vector<std::string> lines_;
    Voice voice_ = VOICE_NORMAL;
    Speaker speaker_ = SP_SNAPPY;
    float typeClock_ = 0, holdClock_ = 0;
    int shown_ = 0, total_ = 0, spoken_ = 0;
    bool dialogueIdle_ = true;  // nothing left to say in the queue
    uint32_t rng_ = 1234567;
    glm::vec3 head_{0}, headFwd_{1, 0, 0};
    // arena
    std::vector<Pellet> pellets_;
    int fired_ = 0;
    float fireClock_ = 0;
    bool hit_ = false, blackout_ = false;
    glm::vec3 returnPoint_{0}, returnPoint2_{0}, arenaStart_{0}, arenaFar_{0};
    // battle
    bool dummyVisible_ = false, spareReady_ = false, spared_ = false, laserWanted_ = false;
    glm::vec3 dummyPos_{0};
    int hp_ = kDummyHp;
    unsigned actsDone_ = 0;
    float wobble_ = 0, cursor_ = 0, skillT_ = 0, lastDamage_ = 0;
    glm::vec3 board_{0}, boardRight_{1, 0, 0}, laserEnd_[2]{};
    HandIn hands_[2];
    bool prevClick_[2] = {false, false};
    bool clickNow_[2] = {false, false}, skipNow_ = false;
    std::vector<StoryButton> buttons_;
    int hover_[2] = {-1, -1};
};

// Geometry for the dialogue box (billboarded to face `eye`), the pellets, the dummy and battle interface, the lasers and
// the blackout cover, for the dynamic decor mesh.
void buildStoryDecor(const Story& story, const glm::vec3& eye, float time, DecorMesh& out);
// Word-wrap `text` to lines of at most `width` characters.
std::vector<std::string> wrapText(const std::string& text, int width);

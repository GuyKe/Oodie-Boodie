#pragma once
#include <glm/glm.hpp>
#include <vector>

#include "game/battle.h"
#include "game/menu.h"
#include "game/savefile.h"
#include "story/deep.h"
#include "story/ruins.h"
#include "story/story.h"

// The whole game's flow, without any rendering/audio/XR: title menu -> a file -> the tutorial with Snappy -> the ruins and the Deep
// (encounters, puzzles, gates, save stars) -> battles in the stone arena -> death and respawn. The app feeds it the player's head and
// hands each frame and acts on the events it returns. Being pure logic, a bot can play it in the tests.
class Game {
public:
    enum State { G_MENU, G_PLAY, G_FADE_TO_BATTLE, G_BATTLE, G_FADE_FROM_BATTLE, G_GAMEOVER };
    struct Input {
        float dt = 1.0f / 72.0f;
        glm::vec3 head{0}, headFwd{0, 0, -1};
        HandIn hands[2];
        bool skip = false;        // A: skip dialogue
        bool pauseDown = false;   // pause button is held (edge detected inside)
    };

    void init(const MapLayout& scaledLayout, const glm::vec3& spawnFloor, const SaveFile& save);
    void update(const Input& in);
    std::vector<StoryEvent> takeEvents() { std::vector<StoryEvent> e; e.swap(events_); return e; }

    State state() const { return state_; }
    bool inMenu() const { return menu_.isOpen(); }
    bool freeMode() const;                 // hands free + thumbstick walking (menu, arena, battles)
    float hoverHeight() const { return state_ == G_MENU ? 3.0f : 0.0f; }  // the title menu floats you above the ground
    bool blackout() const;                 // the view is covered
    bool takeSaveRequest() { bool r = saveRequested_; saveRequested_ = false; return r; }
    const SaveFile& saveFile() const { return save_; }
    SaveFile& saveFile() { return save_; }
    // collision of everything the ruins and the Deep add (pillars, closed gates); true when changed
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);
    void buildStatic(DecorMesh& out);
    // true (and fills out) if there is anything dynamic to draw; the app uploads it (an empty upload clears the old one)
    bool buildDynamic(DecorMesh& out, const glm::vec3& eye, float time);
    bool dynamicWasShown() const { return shownLast_; }

    // pieces, for the app and the tests
    Story& story() { return story_; }
    const Story& story() const { return story_; }
    Ruins& ruins() { return ruins_; }
    Deep& deep() { return deep_; }
    const Deep& deep() const { return deep_; }
    Battle& battle() { return battle_; }
    const Battle& battle() const { return battle_; }
    Menu& menu() { return menu_; }
    int currentSlot() const { return slot_; }
    const SaveSlot& progress() const { return cur_; }
    int playerHp() const { return hp_; }
    int encounterIndex() const { return enc_; }
    glm::vec3 respawnPoint() const;
    void startSlot(int slot);              // what choosing a file does (also for tests)
    void openPause(const glm::vec3& head, const glm::vec3& fwd);
    float gameOverTime() const { return stateT_; }

private:
    void emit(StoryEvent::Type t, int id = 0, glm::vec3 pos = glm::vec3(0), float amount = 0, float gain = 0);
    void collect(std::vector<StoryEvent> src);
    void returnToTitle();
    void applyProgress(const SaveSlot& s);
    SaveSlot snapshot() const;
    void saveAtStar(int star);
    void beginEncounter(int idx, const glm::vec3& head);
    void finishBattle();
    void zoneMusic(const glm::vec3& head);
    BattleOptions battleOptions() const;

    MapLayout L_;
    glm::vec3 spawn_{0};
    SaveFile save_;
    State state_ = G_MENU;
    float stateT_ = 0, playClock_ = 0, menuAge_ = 0;
    bool stateTeleported_ = false;
    std::vector<StoryEvent> events_;
    Story story_;
    Ruins ruins_;
    Deep deep_;
    Battle battle_;
    Menu menu_;
    SaveSlot cur_, checkpoint_;
    int slot_ = 0, hp_ = 20, enc_ = -1, lastRoom_ = -2;
    glm::vec3 returnPoint_{0};
    bool needOpen_ = true, saveRequested_ = false, prevPause_ = false, shownLast_ = false, endingMusic_ = false;
    glm::vec3 head_{0}, fwd_{0, 0, -1};
    HandIn hands_[2];
    std::vector<glm::vec3> ruinsPos_, deepPos_;
    std::vector<uint32_t> ruinsIdx_, deepIdx_;
};

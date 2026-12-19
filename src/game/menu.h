#pragma once
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "decor/decor.h"
#include "game/enemies.h"
#include "game/savefile.h"
#include "story/story.h"  // HandIn, StoryEvent

// The title screen, file select, avatar, settings, bestiary, credits and the pause menu: floating panels you click with a laser.
// Pure logic + geometry (testable headless): the Game owns one and acts on its actions.
class Menu {
public:
    enum Screen { SC_NONE, SC_TITLE, SC_FILES, SC_AVATAR, SC_SETTINGS, SC_EXTRAS, SC_BESTIARY, SC_CREDITS, SC_PAUSE, SC_CONFIRM_DELETE, SC_REMATCH };
    struct Action {
        enum Type { NONE, PLAY_SLOT, RESUME, QUIT_TO_TITLE, SETTINGS_CHANGED, SAVE_CHANGED, TO_LOBBY, REMATCH } type = NONE;
        int slot = 0;
    };
    enum Id { BACK = 9, SLOT0 = 10, DEL0 = 20, COS0 = 40, MUSIC_DN = 50, MUSIC_UP, SFX_DN, SFX_UP, TEXT_DN, TEXT_UP, DIFF, EXTRA_BEST = 60, EXTRA_CREDITS, BEST0 = 70, RESUME = 80, PAUSE_SETTINGS, QUIT, PAUSE_LOBBY,
              YES = 90, NO, PLAY = 1, AVATAR, SETTINGS, EXTRAS, KEY_DEL = 99, KEY0 = 100, REM0 = 300 };

    void setSave(SaveFile* f) { save_ = f; }
    void setLobbyButton(bool on) { lobbyButton_ = on; }   // the pause menu offers RETURN TO LOBBY
    void setSeen(uint32_t mask) { seen_ = mask; }          // the monsters you can rematch
    void open(Screen s, const glm::vec3& head, const glm::vec3& headForward);
    void close() { screen_ = SC_NONE; }
    void recenter(const glm::vec3& head, const glm::vec3& headForward);  // move the panel in front of the head without changing the screen
    bool isOpen() const { return screen_ != SC_NONE; }
    Screen screen() const { return screen_; }
    void setHands(const HandIn h[2]) { hands_[0] = h[0]; hands_[1] = h[1]; }
    void update(float dt, bool pauseButtonDown);
    void activate(int id);   // what a click does (lasers call it; tests too)
    Action takeAction() { Action a = action_; action_ = Action{}; return a; }
    std::vector<StoryEvent> takeEvents() { std::vector<StoryEvent> e; e.swap(events_); return e; }
    void buildDecor(const glm::vec3& eye, float time, DecorMesh& out) const;

    // for tests
    struct Btn {
        int id;
        std::string label;
        float x, y, hw, hh;
        int color;
        bool enabled = true, hot = false;
    };
    const std::vector<Btn>& buttons() const { return btns_; }
    glm::vec3 buttonWorld(int id) const;
    glm::vec3 panelCenter() const { return c_; }
    int hoveredBestiary() const { return bestSel_; }
    bool laserOn(int h) const { return isOpen() && hands_[h].active; }
    glm::vec3 laserEnd(int h) const { return laserEnd_[h]; }
    const HandIn& hand(int h) const { return hands_[h]; }
    Screen backTarget() const;
    static constexpr float kHalfW = 1.3f, kHalfH = 1.0f;

private:
    void layout();
    void ev(int sound, float pitch = 0.0f, float gain = 0.0f);
    void changed() { action_.type = Action::SETTINGS_CHANGED; }
    void go(Screen s);
    glm::vec3 at(float x, float y, float z = 0.0f) const { return c_ + r_ * x + glm::vec3(0, 1, 0) * y + n_ * z; }

    SaveFile* save_ = nullptr;
    Screen screen_ = SC_NONE, from_ = SC_TITLE;
    glm::vec3 c_{0}, r_{1, 0, 0}, n_{0, 0, 1};
    std::vector<Btn> btns_;
    HandIn hands_[2];
    bool prevClick_[2] = {false, false}, prevPause_ = false;
    int hover_[2] = {-1, -1}, lastHover_ = -1, bestSel_ = -1, pendingDelete_ = -1;
    glm::vec3 laserEnd_[2]{};
    std::vector<StoryEvent> events_;
    Action action_;
    float clock_ = 0;
    bool lobbyButton_ = false;
    uint32_t seen_ = 0;
    int flavor_ = 0;
    uint32_t rng_ = 77;
};

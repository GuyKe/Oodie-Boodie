#pragma once
#include "game/game.h"
// Headless tests of the maps and the game logic. group: "maps", "husk", "match", "misc" or "" for all. Returns an exit code.
int runGameTest(const char* group);

// Plays the game without a headset: a head and two hands that go where the test says.
struct Sim {
    Game g;
    Game::Input in;
    std::vector<GameEvent> seen;
    glm::vec3 look{0, 0, -1};
    void tapWatch();                    // a finger of the right hand on the watch, and away again
    void press(float u, float v);       // point at the watch's screen and pull the trigger
    explicit Sim(uint32_t seed = 7, Save s = {}, bool hub = false) { g.init(s, seed, hub ? Z_HUB : Z_FACILITY); restHands(); step(3); }
    void restHands() { for (int h = 0; h < 2; ++h) { in.hands[h].active = true; in.hands[h].rot = {1, 0, 0, 0}; in.hands[h].pos = in.head + glm::vec3(h ? 0.25f : -0.25f, -0.35f, -0.3f); } }
    void step(int n = 1, bool followHands = true);
    void go(const glm::vec3& p) { in.head = p; restHands(); step(2); }
    bool saw(GameEvent::Type t, int id) const { for (const GameEvent& e : seen) if (e.type == t && e.id == id) return true; return false; }
    void click(const char* marker, float x, float y);    // points a hand at a panel and pulls the trigger
};

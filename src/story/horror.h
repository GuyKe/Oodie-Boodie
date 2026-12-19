#pragma once
#include <array>
#include <glm/glm.hpp>
#include <string>
#include <vector>

#include "decor/decor.h"
#include "render/renderer.h"
#include "story/story.h"

// The five horror modes behind the hub's doors. Each lives in its own dark pocket of the world (x = 400, 500, ... 800) and is
// pure logic plus geometry, so a bot can play it headless:
//   0 THE BACKROOMS  a yellow maze; find the EXIT while the Smiler hunts you along the corridors
//   1 THE WOODS      collect six pages; the Tall Man only moves while you are not looking at him
//   2 NIGHT SHIFT    a security office: shut the doors and flash the hall lights until 6 AM, the power is limited
//   3 THE BASEMENT   fetch three fuses and leave; the Keeper hunts by sound, so running is loud
//   4 DON'T LOOK BACK  a long run down a corridor with something faster and faster behind you
// The player moves with the normal arm locomotion in all of them.
class Horror {
public:
    enum Mode { H_BACKROOMS, H_WOODS, H_NIGHT, H_BASEMENT, H_CHASE, H_COUNT };
    enum Result { R_PLAYING, R_WON, R_LOST };

    static glm::vec3 origin(int m) { return {400.0f + 100.0f * m, 0.0f, 0.0f}; }
    static bool inside(const glm::vec3& p) { return p.x >= 380.0f; }
    static int zoneOf(const glm::vec3& p) { return p.x < 380.0f ? -1 : std::min((int)((p.x - 350.0f) / 100.0f), (int)H_COUNT - 1); }
    static const char* name(int m);
    static const char* tagline(int m);
    static const char* hint(int m);   // shown when you arrive

    void init();                       // builds the maze and the waypoint graphs
    void begin(int mode);              // starts a run
    glm::vec3 spawn(int mode) const;
    void update(float dt, const glm::vec3& head, const glm::vec3& fwd, const HandIn hands[2]);
    std::vector<StoryEvent> takeEvents() { std::vector<StoryEvent> e; e.swap(events_); return e; }

    int mode() const { return mode_; }
    Result result() const { return result_; }
    float runTime() const { return t_; }
    float lostTime() const { return lostT_; }          // seconds since you were caught
    std::string statusText() const;                    // one line for the HUD

    void buildStatic(DecorMesh& out);
    // eye/fwd: the player's head; time: seconds (for animation)
    void buildDynamic(DecorMesh& out, const glm::vec3& eye, float time) const;
    bool takeCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx);
    // darkness, fog and the few lights of the current mode
    void applyLighting(const glm::vec3& eye, float time, SceneFrame& scene) const;

    // ---- state, for the tests and the HUD ----
    glm::vec3 monsterPos() const { return monster_; }
    bool hunting() const { return keeper_ != B_PATROL; }   // the Keeper has heard or seen you
    bool monsterActive() const { return monsterOn_; }
    int pages() const { return pages_; }
    static constexpr int kPages = 6;
    glm::vec3 pagePos(int i) const;
    bool pageTaken(int i) const { return pageTaken_[i]; }
    glm::vec3 exitPos(int mode) const;                 // stand here to leave
    float power() const { return power_; }
    int hour() const;                                  // 12, 1 .. 5 (AM); 6 when the shift is over
    bool doorClosed(int side) const { return doorClosed_[side]; }
    int botStage(int side) const { return stage_[side]; }
    glm::vec3 buttonPos(int side, int kind) const;     // kind 0 door, 1 hall light
    int fuses() const { return fuses_; }
    glm::vec3 fusePos(int i) const;
    bool fuseTaken(int i) const { return fuseTaken_[i]; }
    glm::vec3 fuseBoxPos() const;
    bool powerOn() const { return generator_; }
    // the maze, as a graph (cells are 3 m wide, nine by nine)
    static constexpr int kMaze = 9;
    glm::vec3 mazeCell(int i, int j) const;
    std::vector<glm::vec3> mazePath(const glm::vec3& from, const glm::vec3& to) const;   // waypoints along the corridors
    std::vector<glm::vec3> basementPath(const glm::vec3& from, const glm::vec3& to) const;
    float noise() const { return noise_; }

private:
    struct Graph {
        std::vector<glm::vec3> n;
        std::vector<std::vector<int>> adj;
        int add(const glm::vec3& p) { n.push_back(p); adj.emplace_back(); return (int)n.size() - 1; }
        void link(int a, int b) { adj[a].push_back(b); adj[b].push_back(a); }
        int nearest(const glm::vec3& p) const;
        std::vector<int> path(int from, int to) const;   // node indices, from..to (empty if unreachable)
    };
    void emit(StoryEvent::Type t, int id = 0, float amount = 0, float gain = 0);
    void sfx(int id, float pitch = 1.0f, float gain = 1.0f) { emit(StoryEvent::Sfx, id, pitch, gain); }
    void caught();
    void win();
    // monster mover along a graph; returns false when it has no route
    void moveAlong(const Graph& g, glm::vec3& pos, int& node, int& next, const glm::vec3& target, float speed, float dt);

    void updateBackrooms(float dt, const glm::vec3& head, const glm::vec3& fwd);
    void updateWoods(float dt, const glm::vec3& head, const glm::vec3& fwd, const HandIn hands[2]);
    void updateNight(float dt, const glm::vec3& head, const HandIn hands[2]);
    void updateBasement(float dt, const glm::vec3& head, const HandIn hands[2]);
    void updateChase(float dt, const glm::vec3& head);

    void buildBackrooms(DecorBuilder& b);
    void buildWoods(DecorBuilder& b);
    void buildNight(DecorBuilder& b);
    void buildBasement(DecorBuilder& b);
    void buildChase(DecorBuilder& b);
    void collisionFromBuilder(const DecorBuilder& b);
    void nightCollision(std::vector<glm::vec3>& pos, std::vector<uint32_t>& idx) const;

    int mode_ = -1;
    Result result_ = R_PLAYING;
    float t_ = 0, lostT_ = 0;
    uint32_t rng_ = 1;
    float rand01() { rng_ = rng_ * 1664525u + 1013904223u; return (float)(rng_ >> 8) / 16777216.0f; }

    glm::vec3 head_{0}, fwd_{0, 0, -1}, prevHead_{0};
    float noise_ = 0, speed_ = 0, alarm_ = 0;
    std::vector<StoryEvent> events_;

    // the hunter of the current mode
    glm::vec3 monster_{0};
    bool monsterOn_ = false;
    int monsterNode_ = 0, monsterNext_ = -1;
    float monsterYaw_ = 0;
    float stepClock_ = 0;

    // backrooms
    bool openE_[kMaze][kMaze] = {}, openS_[kMaze][kMaze] = {};
    Graph maze_;
    // woods
    bool pageTaken_[kPages] = {};
    int pages_ = 0;
    float seenFlash_ = 0;
    bool seen_ = false;
    // night shift
    float power_ = 100.0f;
    bool doorClosed_[2] = {false, false};
    float lightOn_[2] = {0, 0};          // seconds of hall light left
    int stage_[2] = {0, 0};
    float aiClock_[2] = {0, 0}, doorWait_[2] = {0, 0}, pressCool_[2][2] = {};
    float doorAnim_[2] = {0, 0};          // 0 open .. 1 shut
    float blackout_ = 0;                  // power is out
    bool near_[2][2] = {};
    bool bell_ = false;
    // basement
    bool fuseTaken_[3] = {};
    int fuses_ = 0, placed_ = 0;
    bool generator_ = false, exitOpen_ = false;
    Graph base_;
    enum { B_PATROL, B_INVESTIGATE, B_CHASE } keeper_ = B_PATROL;
    int patrolTarget_ = 0;
    float pause_ = 0, chaseLost_ = 0;
    glm::vec3 heard_{0};
    // chase
    float chaseSpeed_ = 0;

    // geometry
    std::vector<glm::vec3> colPos_;
    std::vector<uint32_t> colIdx_;
    bool colDirty_ = true;
    bool colNightClosed_[2] = {false, false};
    bool built_ = false;
};

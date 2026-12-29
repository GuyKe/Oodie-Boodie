// Sixteen more monkey games. Each lives in a file of its own and is only known here by how it is built, made, played by itself (for the
// tests) and posed (for its picture). What they share: winning and losing, a brawl, and somebody who walks the house looking for you.
#pragma once
#include <functional>

#include "audio/audio.h"
#include "game/arcade.h"

namespace arcade {
constexpr int kMore = 16;
inline Mat paint(const glm::vec3& c, float k = 2.4f) { return Mat(M_PLAIN, c, 0, 1, k); }
inline glm::vec3 aimOf(const HandIn& h) { return glm::normalize(h.rot * glm::vec3(0, -0.35f, -1)); }
glm::quat gripFor(const glm::vec3& dir);                                    // the rotation of a hand that points there

struct More : Mini {
    int id = 0, phase = 0;                   // 0 playing, 1 won, 2 lost
    float overT = 0, tapT[2] = {};
    bool was[2] = {};
    void win(Ctx& c, const std::string& title, int coins, int score, bool more = true);
    void lose(Ctx& c, const std::string& title, const std::string& sub);
    bool over(Ctx& c, const Map& m, float wait = 8);                       // at the top of update: true while the end is being shown
    bool click(Ctx& c, int h);                                            // the trigger went down this frame (once per hand and frame)
    int slapped(Ctx& c, const glm::vec3& at, float r, float speed = 0.45f);   // the hand that hit it, or -1
    virtual void bot(Ctx& c, const Map& m) = 0;                            // plays: moves the head and the hands
    virtual void shot(Ctx& c, const Map& m, int which, glm::vec3& head, glm::vec3& at) = 0;   // sets a scene; 9 is the picture for the menu
};
struct MoreGame { const char* file; void (*build)(Map&); More* (*make)(); };
extern const MoreGame kMoreGame[kMore];

// ---- places
void outdoors(Map& m, const std::string& name, const std::string& file, float size, uint32_t seed);   // an empty square under the sky
void lamps(Map& m, float size, const glm::vec3& col, float power);
void slab(Builder& b, float x0, float z0, float x1, float z1, float y, const glm::vec3& col, float glow = 1.9f);   // painted ground
void tree(Builder& b, const glm::vec3& at, float h, const glm::vec3& leaf, uint32_t seed);
void clouds(Builder& b, const glm::vec3& eye, float t, const glm::vec3& col, int n = 7, float y = 42);
void inkedBox(Builder& b, const glm::vec3& c, const glm::vec3& h, const glm::vec3& col, float line = 0.02f, bool solid = true);   // with black edges
void bar(Builder& b, const glm::vec3& viewer, const glm::vec3& at, float w, float h, float k, const glm::vec3& col);
void blaster(Builder& b, const HandIn& h, const glm::vec3& col, float kick);
void redEdge(Builder& b, const Ctx& c, float k, const glm::vec3& col = glm::vec3(0.7f, 0, 0.05f));
void stroll(ApeLook& q, float phase, float k);                             // swings the arms of somebody who walks

// ---- a fight
struct Foe {
    Walker w;
    float hp = 30, full = 30, scale = 1, speed = 1.3f, dmg = 10, reach = 0.95f, every = 1.4f;
    float cool = 1, wind = 0, stun = 0, hitT = 0, slow = 0, phase = 0, think = 0, back = 0, y = 0;   // back > 0: gone for a while
    int team = 1, kind = 0, fur = 0, hat = 0, score = 0, id = 0, by = -1;   // kind: 0 an ape, 1 a jelly, 2 an ape of stone, 3 drawn by the game
    glm::vec3 tint{2.4f}, push{0}, home{0}, col{1.0f, 0.4f, 0.3f};
    bool ranged = false, boss = false;
    float leash = 0;                                                       // > 0: keeps to within this of home until somebody comes near
    std::string name;
    glm::vec3 mid() const { return w.pos + glm::vec3(0, y + 0.62f * scale, 0); }
};
struct Bolt { glm::vec3 pos, vel; float life, dmg, size; int by, team; glm::vec3 col; float blast; };   // by: -1 you, else an id
struct Fx { glm::vec3 pos, vel; float life, full, size; glm::vec3 col; int kind; };   // 0 a bit, 1 a ring, 2 a puff
struct Brawl {
    std::vector<Foe> foes;
    std::vector<Bolt> bolts;
    std::vector<Fx> fx;
    float hp = 100, full = 100, hurtT = 0, calm = 0, slapT[2] = {}, frozen = 0, shield = 0, heal = 6, respawn = 0;   // respawn > 0: the fallen come back
    int nextId = 1, kills = 0, lastHit = -1;                               // lastHit: who hurt you last
    std::vector<int> fell;                                                 // ids of those beaten since the update before, by hand or otherwise
    std::vector<int> felled;                                               // and those still to be told
    Foe& add(const Map& m, const glm::vec3& at, float hp, float scale = 1);
    int alive(int team = -1) const;
    void hurt(Ctx& c, Foe& f, float dmg, const glm::vec3& from, int by = -1, float push = 2);
    void hurtMe(Ctx& c, float dmg, int by = -1);
    bool slap(Ctx& c, float power);                                        // your hands
    void shoot(Ctx& c, int hand, float speed, float dmg, float size, const glm::vec3& col, float blast = 0);
    void blast(Ctx& c, const glm::vec3& at, float r, float dmg, const glm::vec3& col, int by = -1, int team = 0);
    int aimed(const Ctx& c, int hand, float range, float cone) const;      // whom that hand points at, or -1
    void sparks(Ctx& c, const glm::vec3& at, const glm::vec3& col, int n, float speed = 2);
    void ring(const glm::vec3& at, const glm::vec3& col, float size) { fx.push_back({at, {}, 0.5f, 0.5f, size, col, 1}); }
    void update(Ctx& c, const Map& m);
    void draw(const Ctx& c, const Map& m, SceneFrame& s, Builder& b, bool bars = true) const;
    mutable Walker legs;                                                   // for bot() only
    void bot(Ctx& c, const Map& m, float speed = 2.5f) const;              // walks up and slaps
};

// ---- somebody who is looking for you
struct Seeker {
    Walker w;
    float speed = 1.2f, run = 2.3f, eyes = 9, ears = 1, phase = 0, wait = 0, lost = 0, stun = 0, near = 0;
    bool sees = false, hunting = false;
    glm::vec3 heard{0};
    void hear(Ctx& c, const Map& m, const glm::vec3& at, float loud);      // loud: how far it carries, in metres
    bool update(Ctx& c, const Map& m, bool hidden);                        // true when it has you
};
float handNoise(const Ctx& c, float& cool);                                // how loud your hands were this frame (metres), 0 when quiet
}  // namespace arcade

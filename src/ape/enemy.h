#pragma once
#include "ape/bots.h"
#include "ape/monsters.h"
#include "ape/mode.h"

// Creatures that wander a map and hunt the player. One class with a behaviour per kind so the modes only place them.
constexpr int E_INFECTED = 100;    // a helmeted, mutated ape (can be fought)

struct EnemyEnv {
    const NavGraph* nav = nullptr;
    float noise = 0;             // how far the player is currently heard (metres)
    glm::vec3 look{0, 0, -1};    // where the player faces
};

struct Enemy {
    int kind = M_HOLLOW;
    BotApe body;
    enum State { IDLE, PATROL, INVESTIGATE, CHASE, FROZEN, HANG, WIND } state = PATROL;
    glm::vec3 target{0}, home{0}, lastSeen{0};
    float timer = 0, stride = 0, mouth = 0, stun = 0, attack = 0, hp = 60, hitFlash = 0, step = 0;
    bool alive = true;
    bool hanging() const { return state == HANG; }

    void place(int k, const glm::vec3& p, float yaw);
    // returns true when it catches the player
    bool update(ModeCtx& c, const EnemyEnv& env, Rng& rng);
    void draw(DecorBuilder& b, float time) const;
    glm::vec3 pos() const { return body.nav.pos; }
    float speedOf() const;
    // the player punches / is hit by a thrown thing: only infected apes can be hurt
    bool hurt(ModeCtx& c, float dmg, const glm::vec3& dir);
};

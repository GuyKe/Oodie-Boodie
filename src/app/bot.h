#pragma once
#include <algorithm>
#include <cmath>

#include "game/battle.h"

// A player for the tests: dodges bullets by sampling safe spots and picks menu entries like a kind (or a violent) person would.
struct BattleBot {
    enum Strategy { SPARE, KILL, STALL } strategy = SPARE;  // STALL: only ever CHECKs, never ends the fight
    bool dodge = true;
    int actStep = 0;
    bool clicked = false;
    Battle::Phase last = Battle::P_FINISHED;
    int frame = 0;

    static glm::vec3 pickSpot(const Battle& b, const glm::vec3& head, float dt) {
        const glm::vec3 lo = b.arenaMin(), hi = b.arenaMax();
        const float speed = 2.4f;
        glm::vec3 best = head;
        float bestCost = 1e9f;
        for (float dx = -2.0f; dx <= 2.0f; dx += 0.5f)
            for (float dz = -2.0f; dz <= 2.0f; dz += 0.5f) {
                glm::vec3 p = head + glm::vec3(dx, 0, dz);
                p.x = std::fmin(std::fmax(p.x, lo.x + 0.4f), hi.x - 0.4f);
                p.z = std::fmin(std::fmax(p.z, lo.z + 0.4f), hi.z - 0.4f);
                const float arrive = glm::length(p - head) / speed;
                float cost = 0.05f * glm::length(p - head);
                for (const Bullet& bl : b.bullets())
                    for (float t = 0.0f; t <= 1.6f; t += 0.08f) {
                        const glm::vec3 q = bl.pos + bl.vel * t;
                        if (q.y > p.y + bl.radius || q.y < lo.y - bl.radius) continue;
                        const float dd = std::hypot(q.x - p.x, q.z - p.z);
                        const float k = arrive > 1e-4f ? std::fmin(t / arrive, 1.0f) : 1.0f;
                        const glm::vec3 w = head + (p - head) * k;
                        const float dw = std::hypot(q.x - w.x, q.z - w.z);
                        const float r = bl.radius + 0.42f;
                        const float m = std::fmin(dd, dw);
                        if (m < r) cost += (r - m) * 6.0f * (1.2f - t * 0.5f);
                    }
                if (cost < bestCost) {
                    bestCost = cost;
                    best = p;
                }
            }
        const glm::vec3 d = best - head;
        const float l = glm::length(d);
        if (l < 1e-4f) return head;
        return head + d * std::fmin(1.0f, speed * dt / l);
    }

    // One frame of play; returns the "skip" flag for Battle::update. `head` is moved when dodging.
    bool step(Battle& b, glm::vec3& head, float dt) {
        ++frame;
        const Battle::Phase ph = b.phase();
        if (ph != last) clicked = false;
        last = ph;
        bool skip = false;
        if (ph == Battle::P_INTRO || ph == Battle::P_TALK || ph == Battle::P_END_TALK) skip = (frame % 20) == 0;
        const EnemyDef& d = b.def();
        if (ph == Battle::P_MENU && !clicked) {
            clicked = true;
            if (strategy == STALL) b.activate(Battle::BTN_ACT);
            else if (strategy == KILL) b.activate(Battle::BTN_FIGHT);
            else if (b.spareable()) b.activate(Battle::BTN_MERCY);
            else if (actStep <= (int)d.acts.size()) b.activate(Battle::BTN_ACT);
            else b.activate(Battle::BTN_FIGHT);
        } else if (ph == Battle::P_ACT_MENU && !clicked) {
            clicked = true;
            ++actStep;
            b.activate(strategy == STALL ? (int)Battle::ACT_BASE : Battle::ACT_BASE + std::min(actStep, (int)d.acts.size()));
        } else if (ph == Battle::P_MERCY_MENU && !clicked) {
            clicked = true;
            b.activate(Battle::MERCY_SPARE);
        } else if (ph == Battle::P_SKILL) {
            if (std::fabs(b.skillCursor()) < 0.08f) skip = true;
        }
        if (ph == Battle::P_ENEMY && dodge) head = pickSpot(b, head, dt);
        return skip;
    }
};

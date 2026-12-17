#include "battle_test.h"

#include <cmath>
#include <cstdio>

#include "app/map_build.h"
#include "game/battle.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.3f, %.3f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}

enum Strategy { S_KILL, S_SPARE, S_IDLE_DUCKER };

struct Outcome {
    BattleResult result = BR_NONE;
    int hits = 0, hpLeft = 0, turns = 0, bullets = 0, maxBullets = 0;
    float time = 0;
};

// the bot's head position is the thing bullets test against; it walks to the safest spot of a grid each frame
glm::vec3 pickSpot(const Battle& b, const glm::vec3& head, float dt) {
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
                    // while walking, the bot is somewhere between head and p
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

Outcome fight(int enemy, Strategy s, bool dodge, uint32_t seed) {
    Battle b;
    BattleOptions opt;
    opt.seed = seed;
    const MapLayout& L = mapLayout();
    b.start(&enemyDef(enemy), L, opt);
    glm::vec3 head = b.arenaStart() + glm::vec3(0, 1.6f, 0);
    Outcome o;
    const float dt = 1.0f / 72.0f;
    int actStep = 0;
    bool clickedThisPhase = false;
    Battle::Phase lastPhase = Battle::P_FINISHED;
    for (int f = 0; f < 72 * 600 && !b.finished(); ++f) {
        const Battle::Phase ph = b.phase();
        if (ph != lastPhase) clickedThisPhase = false;
        lastPhase = ph;
        bool skip = false;
        if (ph == Battle::P_INTRO || ph == Battle::P_TALK || ph == Battle::P_END_TALK) skip = (f % 20) == 0;
        if (ph == Battle::P_MENU && !clickedThisPhase) {
            clickedThisPhase = true;
            if (s == S_KILL) b.activate(Battle::BTN_FIGHT);
            else {
                const EnemyDef& d = enemyDef(enemy);
                if (b.spareable()) {
                    b.activate(Battle::BTN_MERCY);
                } else if (actStep <= (int)d.acts.size()) {
                    b.activate(Battle::BTN_ACT);
                } else {
                    b.activate(Battle::BTN_FIGHT);
                }
            }
        } else if (ph == Battle::P_ACT_MENU && !clickedThisPhase) {
            clickedThisPhase = true;
            ++actStep;
            b.activate(Battle::ACT_BASE + std::min(actStep, (int)enemyDef(enemy).acts.size()));
        } else if (ph == Battle::P_MERCY_MENU && !clickedThisPhase) {
            clickedThisPhase = true;
            b.activate(Battle::MERCY_SPARE);
        } else if (ph == Battle::P_SKILL) {
            if (std::fabs(b.skillCursor()) < 0.08f) skip = true;
        }
        if (ph == Battle::P_ENEMY && dodge) head = pickSpot(b, head, dt);
        b.update(dt, head, glm::vec3(1, 0, 0), skip);
        o.maxBullets = std::max(o.maxBullets, (int)b.bullets().size());
        o.time += dt;
        if (b.phase() == Battle::P_DYING) { }
        b.takeEvents();
    }
    o.result = b.finished() ? b.result() : BR_NONE;
    o.hits = b.hitsTaken();
    o.hpLeft = b.playerHp();
    o.turns = b.turn();
    o.bullets = b.bulletsSpawned();
    return o;
}
}  // namespace

int runBattleTest() {
    std::printf("== battle test ==\n");
    for (int e = 0; e < EN_COUNT; ++e) {
        const EnemyDef& d = enemyDef(e);
        std::printf("-- %s (hp %d%s)\n", d.name.c_str(), d.maxHp, d.boss ? ", boss" : "");
        check(!d.attacks.empty() && !d.acts.empty(), "has attacks and acts");
        int mercySum = 0;
        for (const ActDef& a : d.acts) mercySum += a.mercy > 0 ? a.mercy : 0;
        check(mercySum >= 100, "acts can reach full mercy", mercySum);
        Outcome sp = fight(e, S_SPARE, true, 3);
        std::printf("     spare run: result=%d turns=%d hits=%d hp=%d bullets=%d peak=%d time=%.0fs\n", sp.result, sp.turns, sp.hits, sp.hpLeft, sp.bullets, sp.maxBullets, sp.time);
        check(sp.result == BR_WON_SPARE, "sparing wins", sp.result);
        check(sp.bullets > 0, "enemy actually attacks", sp.bullets);
        check(sp.maxBullets <= 260, "bullet cap", sp.maxBullets);
        Outcome kl = fight(e, S_KILL, true, 5);
        std::printf("     kill run:  result=%d turns=%d hits=%d hp=%d bullets=%d time=%.0fs\n", kl.result, kl.turns, kl.hits, kl.hpLeft, kl.bullets, kl.time);
        check(kl.result == BR_WON_KILL || kl.result == BR_DIED, "fighting ends", kl.result);
        Outcome st = fight(e, S_SPARE, false, 7);
        std::printf("     no-dodge:  result=%d hits=%d hp=%d\n", st.result, st.hits, st.hpLeft);
        check(st.hits > 0, "standing still gets you hit", st.hits);
        check(sp.hpLeft >= 1 && sp.result != BR_DIED, "a dodging player survives the spare route", sp.hpLeft);
    }
    std::printf("%s (%d failed)\n", g_fail ? "BATTLE TEST FAILED" : "battle test passed", g_fail);
    return g_fail ? 1 : 0;
}

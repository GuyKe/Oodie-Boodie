#include "battle_test.h"

#include <cmath>
#include <cstdio>

#include "app/map_build.h"
#include "app/bot.h"
#include "game/battle.h"

namespace {
int g_fail = 0;
void check(bool ok, const char* what, double a = 0, double b = 0) {
    std::printf("  [%s] %s", ok ? "PASS" : "FAIL", what);
    if (!ok || a != 0 || b != 0) std::printf("   (%.3f, %.3f)", a, b);
    std::printf("\n");
    if (!ok) ++g_fail;
}

struct Outcome {
    BattleResult result = BR_NONE;
    int hits = 0, hpLeft = 0, turns = 0, bullets = 0, maxBullets = 0;
    float time = 0;
    size_t maxVerts = 0;
    int turnViolations = 0, enemyTurns = 0;   // bullets while it is your turn, or a usable button while it is not
};

Outcome fight(int enemy, BattleBot::Strategy strat, bool dodge, uint32_t seed) {
    Battle b;
    BattleOptions opt;
    opt.seed = seed;
    b.start(&enemyDef(enemy), mapLayout(), opt);
    glm::vec3 head = b.arenaStart() + glm::vec3(0, 1.6f, 0);
    BattleBot bot;
    bot.strategy = strat;
    bot.dodge = dodge;
    Outcome o;
    bool wasEnemy = false;
    const float dt = 1.0f / 72.0f;
    for (int f = 0; f < 72 * 600 && !b.finished(); ++f) {
        const bool skip = bot.step(b, head, dt);
        b.update(dt, head, glm::vec3(1, 0, 0), skip);
        o.maxBullets = std::max(o.maxBullets, (int)b.bullets().size());
        if (b.playerTurn() && !b.bullets().empty()) ++o.turnViolations;
        if (!b.playerTurn() && b.laserOn(0)) ++o.turnViolations;
        if (b.enemyTurn()) for (const StoryButton& bt : b.buttons()) if (bt.enabled) ++o.turnViolations;
        if (b.enemyTurn() && !wasEnemy) ++o.enemyTurns;
        wasEnemy = b.enemyTurn();
        o.time += dt;
        b.takeEvents();
        if (f % 6 == 0) {
            DecorMesh dm;
            buildBattleDecor(b, head, o.time, dm);
            o.maxVerts = std::max(o.maxVerts, dm.vertices.size());
        }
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
        Outcome sp = fight(e, BattleBot::SPARE, true, 3);
        std::printf("     spare run: result=%d turns=%d hits=%d hp=%d bullets=%d peak=%d time=%.0fs\n", sp.result, sp.turns, sp.hits, sp.hpLeft, sp.bullets, sp.maxBullets, sp.time);
        check(sp.result == BR_WON_SPARE, "sparing wins", sp.result);
        check(sp.bullets > 0, "enemy actually attacks", sp.bullets);
        check(sp.turnViolations == 0, "turns never overlap: no bullets on your turn, no actions on theirs", sp.turnViolations);
        check(sp.enemyTurns >= 2, "the monster takes turns", sp.enemyTurns);
        check(sp.maxBullets <= 260, "bullet cap", sp.maxBullets);
        check(sp.maxVerts < 60000, "battle decor fits the dynamic mesh", (double)sp.maxVerts);
        std::printf("     decor peak: %zu vertices\n", sp.maxVerts);
        Outcome kl = fight(e, BattleBot::KILL, true, 5);
        std::printf("     kill run:  result=%d turns=%d hits=%d hp=%d bullets=%d time=%.0fs\n", kl.result, kl.turns, kl.hits, kl.hpLeft, kl.bullets, kl.time);
        check(kl.result == BR_WON_KILL || kl.result == BR_DIED, "fighting ends", kl.result);
        Outcome st = fight(e, BattleBot::SPARE, false, 7);
        std::printf("     no-dodge:  result=%d hits=%d hp=%d\n", st.result, st.hits, st.hpLeft);
        check(st.hits > 0, "standing still gets you hit", st.hits);
        check(sp.hpLeft >= 1 && sp.result != BR_DIED, "a dodging player survives the spare route", sp.hpLeft);
    }
    std::printf("%s (%d failed)\n", g_fail ? "BATTLE TEST FAILED" : "battle test passed", g_fail);
    return g_fail ? 1 : 0;
}

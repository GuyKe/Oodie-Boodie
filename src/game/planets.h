// PLANETS COLLIDE: you are a flying hero, and two worlds are falling into each other. Push one out of the way, or break one.
#pragma once
#include <string>
#include <vector>

#include "game/map.h"

namespace planets {
constexpr float kSize = 40.0f;                       // the home rooftop is this wide
constexpr int kMissions = 6, kMaxLevel = 5, kHeroes = 5;
enum Look { LOOK_MOON, LOOK_EARTH, LOOK_ICE, LOOK_LAVA, LOOK_GIANT, LOOK_DARK };
struct Mission { const char* name; float dist, radius, time; int look, reward; glm::vec3 dir; };
extern const Mission kMission[kMissions];
struct Hero { const char* name; const char* power; const char* text; int needs; glm::vec3 col; };   // needs: missions done
extern const Hero kHero[kHeroes];
enum { HERO_NONE, HERO_COMET, HERO_TITAN, HERO_NOVA, HERO_FROST };

struct Body { glm::vec3 pos{0}, vel{0}; float r = 9, hp = 1, maxHp = 1; };
// two worlds and the pull between them
struct Pair {
    Body b[2];
    float pull = 0;                                  // the acceleration they give each other at the distance they started at
    float pull0 = 1;
    void start(const Mission& m, const glm::vec3& centre);
    void step(float dt);
    glm::vec3 gravity(int i) const;
    float miss(float horizon, float* when = nullptr) const;   // closest the surfaces will come if left alone (<= 0: they hit)
};
float pushAccel(float radius, float strength);       // what your shove gives a world of that size
float punchDamage(float strength, float speed);
int upgradeCost(int level);                          // from this level to the next
float topSpeed(int level, int hero);
float strength(int level, int hero);

void build(Map& m);
}  // namespace planets

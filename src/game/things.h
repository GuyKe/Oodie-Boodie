#pragma once
#include "game/map.h"
#include "game/gore.h"
#include "game/rig.h"
#include "locomotion/collision_world.h"

// Things you can carry, things that come off people, and hats.
enum LootType { L_ROCK, L_BONE, L_SCRAP, L_BATTERY, L_TOY, L_COINS, L_JAR, L_GOLD, L_RUBY, L_EMERALD, L_DIAMOND, L_IDOL, L_ALARM, L_HEART, L_GLOW, L_FUSE, L_COUNT };
struct LootDef { const char* name; int value; float radius, weight, noise; };
extern const LootDef kLoot[L_COUNT];
int rollLoot(int tier, Rng& r);
void drawLoot(Builder& b, int type, float t, uint32_t seed);   // around the origin
void drawHat(Builder& b, int hat, float t);                    // origin = crown of the head, +z forward
void drawBadge(Builder& b);                                   // the early access badge: origin on the chest, +z out

struct Item {
    int type = 0, spot = -1, held = -1;     // held: hand, or -1
    glm::vec3 pos{0}, vel{0}, spin{0};
    glm::quat rot{1, 0, 0, 0};
    uint32_t seed = 1;
    int room = -1;
    bool rest = true, thrown = false, spent = false;
    float ring = 0;                         // alarm clocks: > 0 while wound up (rings below kRing)
};
struct Bang { glm::vec3 pos; float loud; bool ring = false; };   // something hit something

constexpr float kRing = 9.0f, kFuse = 2.5f;   // an alarm clock ticks, then rings
class Items {
public:
    std::vector<Item> list;
    void clear() { list.clear(); }
    void fill(const Map& m, Rng& r);                                      // one thing on (most) loot spots
    void update(float dt, const CollisionWorld& w, const Map& m, std::vector<Bang>& bangs, std::vector<GameEvent>* ev = nullptr);
    int nearest(const glm::vec3& p, float reach) const;
    void draw(Builder& b, const std::vector<uint8_t>& roomVisible, const glm::vec3& eye, float t) const;
};

#pragma once
#include "game/map.h"
#include "game/rig.h"
#include "locomotion/collision_world.h"

// Things you can carry, things that come off people, and hats.
enum LootType { L_ROCK, L_BONE, L_SCRAP, L_BATTERY, L_TOY, L_COINS, L_JAR, L_GOLD, L_RUBY, L_EMERALD, L_DIAMOND, L_IDOL, L_COUNT };
struct LootDef { const char* name; int value; float radius, weight, noise; };
extern const LootDef kLoot[L_COUNT];
int rollLoot(int tier, Rng& r);
void drawLoot(Builder& b, int type, float t, uint32_t seed);   // around the origin
void drawHat(Builder& b, int hat, float t);                    // origin = crown of the head, +z forward

struct Item {
    int type = 0, spot = -1, held = -1;     // held: hand, or -1
    glm::vec3 pos{0}, vel{0}, spin{0};
    glm::quat rot{1, 0, 0, 0};
    uint32_t seed = 1;
    int room = -1;
    bool rest = true, thrown = false;
};
struct Bang { glm::vec3 pos; float loud; };   // something hit something

class Items {
public:
    std::vector<Item> list;
    void clear() { list.clear(); }
    void fill(const Map& m, Rng& r);                                      // one thing on (most) loot spots
    void update(float dt, const CollisionWorld& w, const Map& m, std::vector<Bang>& bangs);
    int nearest(const glm::vec3& p, float reach) const;
    void draw(Builder& b, const std::vector<uint8_t>& roomVisible, const glm::vec3& eye, float t) const;
};

// Blood, flesh and torn-off pieces.
struct Piece {
    int model = 0, skin = 0, keep = 0;
    RigPose pose;
    glm::vec3 origin{0}, pos{0}, vel{0}, axis{1, 0, 0};
    float angle = 0, spin = 0, age = 0, life = 60, blood = 0.7f, radius = 0.16f;
    int hat = 0;
    int heldBy = -1;        // stuck in a hand: positions are set from outside
    glm::mat4 move() const;
};
class Gore {
public:
    std::vector<Piece> pieces;
    void clear() { drops_.clear(); stains_.clear(); pieces.clear(); }
    void burst(const glm::vec3& p, const glm::vec3& dir, int n, float speed, Rng& r);
    void stain(const glm::vec3& p, const glm::vec3& n, float size, int layer, Rng& r);
    void update(float dt, const CollisionWorld& w, Rng& r);
    void draw(Builder& b, const glm::vec3& eye) const;
    void addChars(std::vector<CharDraw>& out, const Map& m) const;
    static void stump(Builder& b, const glm::vec3& p, const glm::vec3& dir, float s);   // the open end of a wound
    size_t drops() const { return drops_.size(); }
private:
    struct Drop { glm::vec3 pos, vel; float size, life; };
    struct Stain { glm::vec3 pos, n, up; float size, age; int layer; };
    std::vector<Drop> drops_;
    std::vector<Stain> stains_;
};

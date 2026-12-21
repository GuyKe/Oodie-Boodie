#pragma once
#include <vector>

#include "ape/types.h"
#include "decor/decor.h"
#include "locomotion/collision_world.h"

// Things you can pick up with a hand (grip), throw, and carry in the backpack on your back.
enum ItemKind {
    I_BOLT, I_SCRAP, I_GOLD, I_DIAMOND, I_ORE, I_FUSE, I_KEY_RED, I_KEY_BLUE, I_PICKAXE, I_FLARE, I_PISTOL, I_SHOTGUN, I_BOTTLE, I_BATTERY, I_RIFLE, I_FUELCAN, I_REPAIR, I_COUNT
};
const char* itemName(int kind);
int itemValue(int kind);          // scraps when sold (0 = not for sale)
bool itemSellable(int kind);
float itemRadius(int kind);       // how close a hand has to be to take it

struct Item {
    int kind = I_BOLT;
    glm::vec3 pos{0}, vel{0};
    glm::quat rot{1, 0, 0, 0};
    glm::vec3 spin{0};
    int heldBy = -1;          // hand index, or -1
    bool resting = false;
    bool gone = false;        // sold, stored, used up
    float timer = 0;          // a lit flare burns for a while
    bool lit = false;
    int ammo = 0;             // guns
    int id = 0;
};

void drawItem(DecorBuilder& b, const Item& it, float time);

class ItemSystem {
public:
    static constexpr int kPackSlots = 6;

    void setWorld(const CollisionWorld* w) { world_ = w; }
    void clear();
    int spawn(int kind, const glm::vec3& pos, const glm::vec3& vel = glm::vec3(0));   // returns the id
    // hands in world space; head and its facing place the backpack behind the shoulders
    void update(float dt, const glm::vec3& head, const glm::vec3& headFwd, const HandIn hands[2], std::vector<GameEvent>& events);
    void draw(DecorBuilder& b, float time) const;
    glm::vec3 packCenter(const glm::vec3& head, const glm::vec3& fwd) const;
    void setPackSlots(int n) { packSlots_ = std::clamp(n, 1, 12); }
    int packSlots() const { return packSlots_; }

    const std::vector<Item>& items() const { return items_; }
    std::vector<Item>& items() { return items_; }
    Item* held(int hand);
    const Item* held(int hand) const;
    Item* find(int id);
    const std::vector<int>& pack() const { return pack_; }
    int packValue() const;
    void clearPack() { pack_.clear(); }
    int packCount(int kind) const;
    bool takeFromPack(int kind);                    // removes one (for puzzles)
    bool addToPack(int kind);                       // false when full
    // Removes every loose item inside the sphere and returns what it was worth. `onlyValuable`: ignores things not for sale.
    int collectInside(const glm::vec3& center, float radius, bool* tookAny = nullptr);
    // removes free items of this kind within r of p (a fuse dropped in its socket); returns true if one was taken
    bool consumeNear(int kind, const glm::vec3& p, float r);
    void dropEverything(const glm::vec3& at);       // when you die: the backpack spills
    size_t liveCount() const;

private:
    void physics(Item& it, float dt);
    const CollisionWorld* world_ = nullptr;
    std::vector<Item> items_;
    std::vector<int> pack_;
    int packSlots_ = 4;
    int nextId_ = 1;
    bool prevGrip_[2] = {false, false};
};

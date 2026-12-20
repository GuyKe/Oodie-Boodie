#pragma once
#include <vector>

#include "ape/body.h"
#include "ape/types.h"
#include "decor/decor.h"
#include "locomotion/collision_world.h"

// Blood, flying limbs and stains. Bodies come apart into gibs that fly, bounce, bleed and settle; droplets leave decals on whatever
// they hit. All of it is drawn into the dynamic mesh by draw().
class Gore {
public:
    void setWorld(const CollisionWorld* w) { world_ = w; }
    void clear();
    void update(float dt);

    // a spray of droplets
    void blood(const glm::vec3& pos, const glm::vec3& dir, int count, float speed = 3.0f, float spread = 0.5f);
    // one gib, bleeding for `bleedSeconds`; returns its id
    int gib(int kind, const glm::vec3& pos, const glm::vec3& vel, const ApeLook& look, float size = 1.0f, float bleedSeconds = 2.5f, const glm::quat& rot = glm::quat(1, 0, 0, 0), int parts = 0);
    // a whole ape bursting into chunks (a shotgun at point-blank range, a hard landing)
    void burst(const ApeFigure& f, const glm::vec3& vel);
    // a stain on a surface
    void splat(const glm::vec3& pos, const glm::vec3& normal, float size, bool fresh = true);
    // a pool of blood spreading under `pos` (found on the floor below)
    void pool(const glm::vec3& pos, float size);
    glm::vec3 gibPos(int id) const;
    glm::vec3 gibVel(int id) const;
    void setGibVel(int id, const glm::vec3& v);

    void draw(DecorBuilder& b, const glm::vec3& eye) const;

    size_t gibCount() const { return gibs_.size(); }
    size_t dropCount() const { return drops_.size(); }
    size_t decalCount() const { return decals_.size(); }
    size_t settledCount() const;
    bool lastSplatWall() const { return lastWall_; }
    static constexpr size_t kMaxGibs = 48, kMaxDrops = 420, kMaxDecals = 320;

private:
    struct Gib {
        int id, kind;
        glm::vec3 pos, vel;
        glm::quat rot;
        glm::vec3 spin;
        ApeLook look;
        float size, bleed, age = 0, drip = 0;
        int parts = 0;
        bool settled = false;
        int bounces = 0;
    };
    struct Drop {
        glm::vec3 pos, vel;
        float life, size;
        bool fresh;
    };
    struct Decal {
        glm::vec3 pos, normal;
        float size, age, spin;
        bool fresh;
        int seed;
    };
    void addDecal(const glm::vec3& p, const glm::vec3& n, float size, bool fresh);
    bool cast(const glm::vec3& from, const glm::vec3& dir, float dist, float radius, CastHit& hit) const;

    const CollisionWorld* world_ = nullptr;
    std::vector<Gib> gibs_;
    std::vector<Drop> drops_;
    std::vector<Decal> decals_;
    Rng rng_{777};
    int nextId_ = 1;
    bool lastWall_ = false;
};

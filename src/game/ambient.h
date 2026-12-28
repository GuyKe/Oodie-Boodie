#pragma once
#include "game/gore.h"
#include "game/husk.h"

// Everything that lives in a map without being part of the game: dripping water, dying lamps, steam, dust, vermin, flies and the dead.
class Ambient {
public:
    struct Body { int skin = 0, parts = PART_ALL, room = -1, kind = 0; RigPose pose; glm::vec3 pos{0}, wound{0}; };   // apes that did not make it
    void build(const Map& m, uint32_t seed);
    void update(float dt, const Map& m, const glm::vec3& eye, bool quiet, std::vector<GameEvent>& ev);
    void scare(const glm::vec3& p, float loud);               // vermin runs from noise
    void draw(Builder& b, const std::vector<uint8_t>& vis, const glm::vec3& eye, const glm::vec3& look, float t, bool lamp, const CollisionWorld& w) const;
    void addChars(std::vector<CharDraw>& out, const std::vector<uint8_t>& vis, const glm::vec3& eye) const;
    bool flash(DynLight& l) const;                            // the light of the sparks
    const std::vector<Body>& bodies() const { return bodies_; }
    size_t rats() const { return rats_.size(); }
private:
    struct Drip { glm::vec3 top; float floor, period, t; int room; };
    struct Steam { glm::vec3 pos, dir; int room; float phase; };
    struct Fuse { glm::vec3 pos; int room; float t, lit; };
    struct Spark { glm::vec3 pos, vel; float life; };
    struct Rat { Walker walk; float wait, run, phase; int room; };
    struct Bug { glm::vec3 pos; float yaw, wait, run; int room; };
    bool seen(const std::vector<uint8_t>& vis, int room) const { return room < 0 || room >= (int)vis.size() || vis[room]; }
    std::vector<Drip> drips_;
    std::vector<Steam> steam_;
    std::vector<Fuse> fuses_;
    std::vector<Spark> sparks_;
    std::vector<Rat> rats_;
    std::vector<Bug> bugs_;
    std::vector<Body> bodies_;
    Rng r_{5};
    float groan_ = 12, buzz_ = 0, flash_ = 0;
    glm::vec3 flashAt_{0};
};

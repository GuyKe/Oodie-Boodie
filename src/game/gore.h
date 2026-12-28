#pragma once
#include "game/map.h"
#include "game/rig.h"

// Blood, flesh and torn-off pieces.
struct Piece {
    int model = 0, skin = 0, keep = 0;
    RigPose pose;                 // as it was when it came off
    RigInput limbs;               // with `limp`: the arms of a body fall by gravity
    bool limp = false;
    glm::vec3 origin{0}, wound{0};   // in the pose's space: the point that is moved around, and the open end
    glm::vec3 pos{0}, vel{0}, spin{0};
    glm::quat rot{1, 0, 0, 0}, grip{1, 0, 0, 0};
    float age = 0, life = 90, blood = 0.55f, radius = 0.12f, bleed = 6;
    int hat = 0, heldBy = -1;     // stuck in a hand: position and turn are set from outside
    bool gripSet = false, rest = false, pooled = false, stump = true;
    uint32_t id = 0;
    glm::vec3 handP[2]{}, handV[2]{};
    glm::mat4 move() const;
    glm::vec3 at(const glm::vec3& p) const { return pos + rot * (p - origin); }
};

class Gore {
public:
    std::vector<Piece> pieces;
    void clear();
    uint32_t add(Piece p);                                                                                     // returns the piece's id
    // liquids
    void burst(const glm::vec3& p, const glm::vec3& dir, int n, float speed, Rng& r);
    void stain(const glm::vec3& p, const glm::vec3& n, float size, int layer, Rng& r);
    void mark(const glm::vec3& p, const glm::vec3& n, const glm::vec3& up, float w, float h, int layer, float alpha = 0.95f, float life = 150);   // a print or a trail, turned as asked
    void pool(const glm::vec3& p, const CollisionWorld& w, float size, Rng& r);                                // spreads slowly on the floor below p
    void splash(const glm::vec3& p, const glm::vec3& n, float size, const CollisionWorld& w, Rng& r);          // a wall or floor that something burst against
    void bleed(const glm::vec3& p, const glm::vec3& dir, float t, float power, float dt, Rng& r);              // an artery: spurts with the heartbeat, weaker as t grows
    float wetAt(const glm::vec3& p) const;                                                                     // 0..1: fresh blood under this point
    // solids
    void chunks(const glm::vec3& p, const glm::vec3& dir, int n, float speed, Rng& r);                         // meat and splinters of bone
    void gut(uint32_t a, const glm::vec3& la, uint32_t b, const glm::vec3& lb, float len, Rng& r);             // hangs between two pieces (points in their pose space), snaps when pulled
    void sinew(const glm::vec3& a, const glm::vec3& b, uint32_t piece, const glm::vec3& local, Rng& r);        // threads from a wound to the piece that leaves it
    void strain(const glm::vec3& seam, const glm::vec3& dir, float amount) { tears_.push_back({seam, dir, amount}); }   // this frame: skin that is about to give

    void update(float dt, const CollisionWorld& w, Rng& r, std::vector<GameEvent>* ev = nullptr);
    void draw(Builder& b, const glm::vec3& eye) const;
    void addChars(std::vector<CharDraw>& out, const Map& m, const glm::vec3& eye) const;
    static void stump(Builder& b, const glm::vec3& p, const glm::vec3& dir, float s, int part = PART_ARM_L, float t = 0);   // the open end of a wound
    size_t drops() const { return drops_.size(); }
    size_t stains() const { return stains_.size(); }
    size_t bits() const { return bits_.size(); }
    size_t ropes() const { return ropes_.size(); }
private:
    struct Drop { glm::vec3 pos, vel; float size, life; };
    struct Stain { glm::vec3 pos, n, up; float w, h, age, life, grow, alpha; int layer; bool hang; };           // hang: pos is the top edge and it grows down
    struct Bit { glm::vec3 pos, vel, axis; float angle, spin, size, age; int kind; bool rest, marked; uint32_t seed; };
    struct Rope { std::vector<glm::vec3> p, q; float seg, r, age, life, floor; uint32_t a, b; glm::vec3 la, lb; bool fixedA, fixedB; int kind; };
    struct Tear { glm::vec3 p, d; float k; };
    const Piece* find(uint32_t id) const;
    void push(const Stain& s);
    std::vector<Drop> drops_;
    std::vector<Stain> stains_;
    std::vector<Bit> bits_;
    std::vector<Rope> ropes_;
    std::vector<Tear> tears_;
    uint32_t next_ = 1;
    float time_ = 0;
};

// one step of a ball that bounces and rolls; returns the speed it hit something with (0 = it did not)
float ballStep(float dt, const CollisionWorld& w, glm::vec3& pos, glm::vec3& vel, float r, float bounce, bool& rest);
